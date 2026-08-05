/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <stm32l0xx.h>
#include <cube_hal.h>
#include <radio.h>
#include <timer.h>
#include <timecode.h>
#include <utilities.h>
#include <cli.h>
#include <settings.h>
#include <channels.h>
#include <leds.h>
#include <SDK_EVAL_Com.h>
#include <SDK_UTILS_Timers.h>
#include <stm32l0xx_nucleo.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// #define TC_DEBUG

#define SUBGHZ_PAYLOAD_SIZE 32

/* Only broadcast while LTC has been received within this window. */
#define LTC_ACTIVE_TIMEOUT_NS 1000000000ull /* 1 s */

struct __attribute__((packed)) subghz_payload {
    uint8_t  type;            /* paylod type: 0 = time_bcast, 1-255 = rsvd */
    uint8_t  badd[4];         /* broadcaster address */
    uint8_t  reference;       /* 0 = local, 1 = GNSS, 2 = EXT, 3-255 = rsvd */
    uint8_t  time_format;     /* 0 = second.frac_second 32bit+32bit, 1-255 = rsvd */
    uint8_t  time[8];         /* sst time */
    uint16_t time_to_next_ms; /* time to next packet in ms,used at rx to set sleep time*/
    uint8_t  rsvd[15];        /* rsvd for future use */
};
static_assert(sizeof(struct subghz_payload) == SUBGHZ_PAYLOAD_SIZE, "Payload size is wrong");

/* Persistent settings (channel + broadcaster id) and RAM-only debug flag. */
static tcb_settings_t g_settings;
static volatile int   g_debug_on        = 0; /* RAM-only, default off */
static volatile int   g_sniffer_on      = 0; /* RAM-only, default off */
static volatile int   g_channel_pending = 0; /* apply channel in idle window */
static uint8_t        g_pending_channel = CHAN_UNSET;

/* ---- CLI application interface (see cli.h) ---- */
uint8_t app_get_channel(void)
{
    return g_settings.channel;
}

enum app_config_status app_set_channel(uint8_t channel)
{
    if (!channel_is_valid(channel)) {
        return APP_CONFIG_INVALID;
    }
    g_pending_channel = channel;
    g_channel_pending = 1;
    return APP_CONFIG_OK;
}

void app_get_badd(uint8_t out[4])
{
    for (int i = 0; i < 4; ++i) {
        out[i] = g_settings.badd[i];
    }
}

int app_set_badd(const uint8_t in[4])
{
    for (int i = 0; i < 4; ++i) {
        g_settings.badd[i] = in[i];
    }
    return settings_save(&g_settings) ? 1 : 0;
}

int app_get_debug(void)
{
    return g_debug_on;
}

void app_set_debug(int on)
{
    g_debug_on = on ? 1 : 0;
}

int app_get_sniffer(void)
{
    return g_sniffer_on;
}

void app_set_sniffer(int on)
{
    g_sniffer_on = on ? 1 : 0;
}

int app_get_tx_led(void)
{
    return g_settings.led_green;
}

int app_set_tx_led(int on)
{
    g_settings.led_green = on ? 1 : 0;
    int saved            = settings_save(&g_settings) ? 1 : 0;
    led_set_green_enabled(on);
    return saved;
}

int app_get_ltc_led(void)
{
    return g_settings.led_blue;
}

int app_set_ltc_led(int on)
{
    g_settings.led_blue = on ? 1 : 0;
    int saved           = settings_save(&g_settings) ? 1 : 0;
    led_set_blue_enabled(on);
    return saved;
}

int32_t app_get_air_delay_us(void)
{
    return g_settings.air_delay_us;
}

int app_set_air_delay_us(int32_t air_delay_us)
{
    g_settings.air_delay_us = air_delay_us;
    return settings_save(&g_settings) ? 1 : 0;
}

/* Broadcaster id is "unset" when all four octets are zero. */
static int badd_is_set(const uint8_t b[4])
{
    return (b[0] | b[1] | b[2] | b[3]) != 0u;
}

/* Derive a practically-unique broadcaster id from the MCU 96-bit unique device
 * id, mixed with the boot-time timer for extra entropy, so each bridge gets its
 * own id instead of sharing a hard-coded one. Never returns 0.0.0.0 (the unset
 * sentinel). */
static void generate_random_badd(uint8_t out[4])
{
    uint32_t seed =
        HAL_GetUIDw0() ^ HAL_GetUIDw1() ^ HAL_GetUIDw2() ^ (uint32_t)timer_get_time_ns();
    srand(seed);
    uint32_t r;
    do {
        r = ((uint32_t)rand() << 17) ^ ((uint32_t)rand() << 1) ^ (uint32_t)rand();
    } while (r == 0u);
    out[0] = (uint8_t)(r >> 24);
    out[1] = (uint8_t)(r >> 16);
    out[2] = (uint8_t)(r >> 8);
    out[3] = (uint8_t)r;
}

static void apply_pending_channel(void)
{
    if (!g_channel_pending) {
        return;
    }

    uint8_t channel   = g_pending_channel;
    g_channel_pending = 0;
    if (radio_set_channel(channel) != 0) {
        printf("error: radio retune failed for channel %u\r\n", (unsigned)channel);
        return;
    }

    g_settings.channel = channel;
    int saved          = settings_save(&g_settings) ? 1 : 0;
    printf(
        "channel set to %u (%lu kHz)%s\r\n",
        (unsigned)channel,
        (unsigned long)(channel_to_freq_hz(channel) / 1000u),
        saved ? ", saved" : ", EEPROM save failed (not persisted)");
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == M2S_GPIO_PIN_IRQ) {
        s2lp_irq_handler();
    }
    else if (GPIO_Pin == GPIO_PIN_7) {
        Timecode_OnInputRisingFallingEdge();
    }
}

/**
 * Converts a uint64_t value to a decimal string.
 * @param value The value to convert.
 * @param buf The buffer to write the string into.
 * @param size The size of the buffer.
 * @return The length of the string, or -1 if the buffer is too small.
 */
int uint64_to_decimal_string(uint64_t value, char *buf, size_t size)
{
    char tmp[21];    // Max length for uint64_t is 20 digits + null terminator
    int  len = 0;
    // Handle zero explicitly
    if (value == 0) {
        if (size < 2)
            return -1;
        buf[0] = '0';
        buf[1] = '\0';
        return 1;
    }
    // Convert digits in reverse order
    while (value > 0) {
        tmp[len++] = '0' + (value % 10);
        value /= 10;
    }
    if (size <= len)
        return -1;    // Not enough space
    // Reverse the string into the output buffer
    for (int i = 0; i < len; ++i) {
        buf[i] = tmp[len - i - 1];
    }
    buf[len] = '\0';
    return len;
}

static void prepare_payload(
    struct subghz_payload *payload,
    int32_t               *offset,
    uint64_t              *readtime,
    uint64_t              *txtime,
    uint64_t              *ltc_time_ns_out,
    uint64_t              *payload_time_ns_out)
{
    uint64_t tc_read_time_ns;
    uint64_t tc_time_ns = timecode_get_time_ns(&tc_read_time_ns);
    *ltc_time_ns_out    = tc_time_ns;
    *txtime             = radio_get_next_tx_time_ns();
    int32_t dt_ns       = *txtime - tc_read_time_ns;

    tc_time_ns += dt_ns;
    /* Compensate for the LTC-edge → over-the-air propagation delay. Default
     * is the empirically-calibrated baseline value; tune per board via the
     * `air_delay` CLI command (see settings.h). */
    tc_time_ns = (uint64_t)((int64_t)tc_time_ns - (int64_t)g_settings.air_delay_us * 1000);

    *payload_time_ns_out = tc_time_ns;

    uint32_t sec       = tc_time_ns / 1000000000llu;
    uint32_t frac_secs = sst_convert_to_frac_secs((tc_time_ns % 1000000000llu));

    for (int i = 0; i < 4; ++i) {
        payload->time[i] = (sec >> (i * 8)) & 0xFF;
    }

    for (int i = 0; i < 4; ++i) {
        payload->time[i + 4] = (frac_secs >> (i * 8)) & 0xFF;
    }
    *offset   = dt_ns;
    *readtime = tc_read_time_ns;
}

#ifdef TC_DEBUG
static void print_last_timecode()
{
    static int      last_tc_f = -1;
    static char     buf[64];
    int             tc_h;
    int             tc_m;
    int             tc_s;
    int             tc_f;
    uint64_t        reception_time;
    static uint64_t last_reception_time = 0;
    timecode_get(&tc_h, &tc_m, &tc_s, &tc_f, &reception_time);
    uint64_to_decimal_string(reception_time, buf, 64);
    if (last_reception_time != reception_time) {
        printf("%02d:%02d:%02d.%02d received at %s\r\n", tc_h, tc_m, tc_s, tc_f, buf);
        last_reception_time = reception_time;
    }
}
#endif

/* Scratch buffers for the optional debug printf in the main loop. */
static char buf1[32];
static char buf2[32];
static char buf3[32];
static char buf4[32];

/* Dump a sniffed packet: reception time (ns, monotonic since boot) followed by
 * the raw bytes as received off the air. */
static void print_sniffed_packet(const uint8_t *buf, uint8_t len, uint64_t rx_time_ns)
{
    static char tbuf[21];
    uint64_to_decimal_string(rx_time_ns, tbuf, sizeof(tbuf));
    printf("[%s ns] rx %u bytes:", tbuf, (unsigned)len);
    for (uint8_t i = 0; i < len; ++i) {
        printf(" %02x", (unsigned)buf[i]);
    }
    printf("\r\n");
}

/* One iteration of sniffer mode: park TX and arm RX on first entry, drain any
 * received packet to the console, and keep the console + LEDs serviced. A
 * pending channel change is applied by briefly dropping out of RX so the retune
 * happens with the radio idle, then re-arming on the new channel. */
static void sniffer_loop_iteration(void)
{
    static int sniffer_active = 0;

    if (!sniffer_active) {
        radio_set_tx_enabled(0); /* no hardware TX trigger while listening */
        radio_sniffer_start();
        sniffer_active = 1;
        printf(
            "sniffer on: listening on channel %u (%lu kHz)\r\n",
            (unsigned)radio_get_channel(),
            (unsigned long)(channel_to_freq_hz(radio_get_channel()) / 1000u));
    }

    uint8_t  rxbuf[SUBGHZ_PAYLOAD_SIZE];
    uint8_t  rxlen;
    uint64_t rxtime;
    if (radio_sniffer_poll(rxbuf, sizeof(rxbuf), &rxlen, &rxtime)) {
        print_sniffed_packet(rxbuf, rxlen, rxtime);
    }

    if (g_channel_pending) {
        radio_sniffer_stop();
        apply_pending_channel();
        radio_sniffer_start();
    }

    cli_poll();
    leds_poll();
    radio_service_events();

    if (!g_sniffer_on) {
        radio_sniffer_stop();
        sniffer_active = 0;
        printf("sniffer off\r\n");
    }
}

int main(void)
{
    uint32_t offset;
    uint64_t rx_time;
    uint64_t tx_time;
    uint64_t ltc_time_ns;
    uint64_t payload_time_ns;

    static struct subghz_payload payload = {
        .type            = 16,                       /* paylod type: 0 = time_bcast, 1-255 = rsvd */
        .badd            = {0x00, 0x07, 0xed, 0x2c}, /* broadcaster address */
        .reference       = 0, /* 0 = local, 1 = GNSS, 2 = EXT, 3-255 = rsvd */
        .time_format     = 0, /* 0 = second.frac_second 32bit+32bit, 1-255 = rsvd */
        .time            = {1, 2, 3, 4, 5, 6, 7, 8}, /* sst time */
        .time_to_next_ms = 500 /* time to next packet in ms,used at rx to set sleep time*/
    };

    HAL_Init();
    SystemClock_Config();
    /* Re-tune SysTick against the post-SystemClock_Config core frequency so
     * HAL_Delay / HAL_GetTick run at the correct rate. */
    SdkStartSysTick();
    BSP_LED_Init(LED2); /* onboard LD2 (PA5); radio TX path toggles this */

    /* DMA1 RCC clock must be enabled before BSP_COM_Init: BSP_COM_Init
     * configures the USART2 RX/TX DMA channels via HAL_DMA_Init, which
     * writes channel registers that are gated by the DMA1 clock.
     *
     * Cortex-M0+ has 2 priority bits (range 0-3, 0 = highest). Priority
     * scheme used by this project:
     *   TIM6   = 0  (highest)
     *   TIM2   = 1
     *   TIM22  = 2  (LTC capture)
     *   3      = everything else (DMA, USART2, S2-LP IRQ — lowest priority) */
    __HAL_RCC_DMA1_CLK_ENABLE();
    HAL_NVIC_SetPriority(DMA1_Channel4_5_6_7_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel4_5_6_7_IRQn);

    /* BSP_COM_Init owns the USART2 handle, GPIO AF, DMA channels, and NVIC.
     * Must run before SdkEvalComInit, which starts the RX DMA on that
     * handle. */
    BSP_COM_Init(COM1);
    /* BSP sets USART2_IRQn to preempt-priority 1, which would preempt TIM2
     * (also 1) and the LTC-capture path. Console UART must be the lowest
     * priority of all interrupts in this project. */
    HAL_NVIC_SetPriority(USART2_IRQn, 3, 0);
    SdkEvalComInit();
    SdkEvalComBaudrate(115200);
    timer_init();
    leds_init();
    timecode_init();
    /* radio_init() return is intentionally ignored: it logs + latches the
     * error LED on failure. Subsequent settings_load / radio_set_channel
     * calls share the same SPI bus and will no-op silently if it is dead;
     * the CLI still comes up for diagnostics. */
    (void)radio_init(SUBGHZ_PAYLOAD_SIZE);

    /* Load persisted settings and apply them. If a valid channel was restored
     * from EEPROM, tune the radio to it; otherwise leave the channel unset so
     * the main loop keeps the radio parked until the user configures one. */
    settings_load(&g_settings);
    if (channel_is_valid(g_settings.channel)) {
        if (radio_set_channel(g_settings.channel) != 0) {
            printf(
                "radio: retune failed for saved channel %u; channel unset\r\n",
                (unsigned)g_settings.channel);
            g_settings.channel = CHAN_UNSET;
        }
    }
    g_pending_channel = g_settings.channel;

    /* Assign and persist a random broadcaster id the first time we boot without
     * one (blank EEPROM or id never configured). */
    if (!badd_is_set(g_settings.badd)) {
        generate_random_badd(g_settings.badd);
        int wrote = settings_save(&g_settings);
        printf(
            "bcast id not set; generated %u.%u.%u.%u%s\r\n",
            g_settings.badd[0],
            g_settings.badd[1],
            g_settings.badd[2],
            g_settings.badd[3],
            wrote ? ", saved" : " (EEPROM save failed)");
    }

    memcpy(payload.badd, g_settings.badd, sizeof(payload.badd));
    led_set_blue_enabled(g_settings.led_blue);
    led_set_green_enabled(g_settings.led_green);

    printf("system is ready at %lu Hz\r\n", SystemCoreClock);

#ifndef TC_DEBUG
    /* Announce whether the radio is active. Tracked so the main loop can print a
     * single "radio active" line when the user later sets a channel. */
    int radio_active_announced;
    if (channel_is_valid(g_settings.channel)) {
        printf(
            "radio active on channel %u (%lu kHz)\r\n",
            (unsigned)g_settings.channel,
            (unsigned long)(channel_to_freq_hz(g_settings.channel) / 1000u));
        radio_active_announced = 1;
    }
    else {
        printf("channel not set; radio is not active. set a channel via the CLI\r\n");
        radio_active_announced = 0;
    }
#endif

    cli_init();

    while (1) {
#ifndef TC_DEBUG
        /* No channel configured: keep the radio TX trigger parked and never
         * broadcast or sniff. Only the console is serviced so the user can set a
         * channel; once set, apply_pending_channel() promotes it and the next
         * iteration resumes normal operation. */
        if (!channel_is_valid(g_settings.channel)) {
            radio_set_tx_enabled(0);
            apply_pending_channel();
            cli_poll();
            leds_poll();
            radio_service_events();
            radio_active_announced = 0;
            continue;
        }
        if (!radio_active_announced) {
            printf(
                "radio active on channel %u (%lu kHz)\r\n",
                (unsigned)g_settings.channel,
                (unsigned long)(channel_to_freq_hz(g_settings.channel) / 1000u));
            radio_active_announced = 1;
        }

        /* Sniffer mode: listen on the current channel and dump every received
         * packet instead of broadcasting. */
        if (g_sniffer_on) {
            sniffer_loop_iteration();
            continue;
        }

        /* Wait for the next scheduled TX, servicing the console meanwhile. */
        while (!radio_is_ready()) {
            cli_poll();
            leds_poll();
            radio_service_events();
        }
        /* Only broadcast while LTC is being received (within the guard window)
         * AND a real round-second timecode has been latched. The latter guards
         * the post-reset acquisition window: timecode_is_active() turns true on
         * the first decoded LTC edge, but the broadcast timestamp is still zero
         * until a full frame is captured — transmitting then emits a packet with
         * an invalid (seconds == 0) timestamp. If LTC has been absent longer than
         * the guard window, stop transmitting. The S2LP is triggered in hardware
         * (TIM2->PA0), so we must gate that trigger, not just skip the FIFO
         * refill. */
        if (timecode_is_active(LTC_ACTIVE_TIMEOUT_NS) && timecode_has_time()) {
            radio_set_tx_enabled(1);
            memcpy(payload.badd, g_settings.badd, sizeof(payload.badd));
            prepare_payload(&payload, &offset, &rx_time, &tx_time, &ltc_time_ns, &payload_time_ns);
            s2lp_transmit(&payload, SUBGHZ_PAYLOAD_SIZE);

            if (g_debug_on) {
                uint64_to_decimal_string(rx_time, buf1, 32);
                uint64_to_decimal_string(tx_time, buf2, 32);
                uint64_to_decimal_string(ltc_time_ns, buf3, 32);
                uint64_to_decimal_string(payload_time_ns, buf4, 32);
                printf("dt=%u rx=%s tx=%s ltc=%s pay=%s\r\n", offset, buf1, buf2, buf3, buf4);
            }
        }
        else {
            radio_set_tx_enabled(0);
        }
        radio_clear_ready();

        /* Apply a pending channel change now (radio idle until next trigger). */
        apply_pending_channel();

        cli_poll();
        leds_poll();
        radio_service_events();
#else
        print_last_timecode();
#endif
    }
}
