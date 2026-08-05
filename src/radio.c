/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "radio.h"
#include <stdarg.h>
#include <string.h>
#include <S2LP_Radio.h>
#include <S2LP_PktBasic.h>
#include <S2LP_Gpio.h>
#include <S2LP_Commands.h>
#include <S2LP_General.h>
#include <S2LP_CORE_GPIO.h>
#include <S2LP_CORE_SPI.h>
#include <s2lp.h>
#include <s2915a1.h>
#include <stm32l0xx_nucleo.h>
#include <s2lp_configuration.h>
#include <channels.h>
#include <leds.h>
#include <oat_compat.h>
#include <stm32l0xx.h>
#include <cube_hal.h>

/* S2-LP EXTI IRQ preemption priority. Lowest priority on the platform
 * (Cortex-M0+ valid range 0-3, 3 = lowest); sits below the timer group
 * (TIM6=0, TIM2=1, TIM22=2 — see comment in main.c). */
#define S2LP_IRQ_PRIORITY 0x03

SRadioInit xRadioInit = {BASE_FREQUENCY, MODULATION_SELECT, DATARATE, FREQ_DEVIATION, BANDWIDTH};

PktBasicInit xBasicInit = {
    PREAMBLE_LENGTH,
    SYNC_LENGTH,
    SYNC_WORD,
    VARIABLE_LENGTH,
    EXTENDED_LENGTH_FIELD,
    CRC_MODE,
    EN_ADDRESS,
    EN_FEC,
    EN_WHITENING};

SGpioInit xGpioIRQ = {S2LP_GPIO_3, S2LP_GPIO_MODE_DIGITAL_OUTPUT_LP, S2LP_GPIO_DIG_OUT_IRQ};

SGpioInit xGpioIRQ_tx = {S2LP_GPIO_0, S2LP_GPIO_MODE_DIGITAL_INPUT, S2LP_GPIO_DIG_IN_TX_COMMAND};

uint32_t M2S_GPIO_PIN_IRQ;

volatile int             pkt_count   = 0;
volatile int             prepareTx   = 0;
volatile FlagStatus      xTxDoneFlag = RESET;
S2LPIrqs                 xIrqStatus;
static TIM_HandleTypeDef htim2;
static uint64_t          last_transmit_time_ns;
static uint8_t           current_channel = CHAN_UNSET; /* no channel until radio_set_channel() */
uint64_t                 timer_get_time_ns();

/* Sniffer (RX) state. rx_ready_flag is set from the S2-LP IRQ when a packet
 * lands in the FIFO; rx_time_ns is the reception timestamp captured in that
 * ISR. The FIFO is drained from thread mode (radio_sniffer_poll) — single-shot
 * RX returns to READY on receive, so nothing overwrites the FIFO until we
 * re-arm, and the 64-bit timestamp read is masked against the ISR writer. */
static volatile FlagStatus rx_ready_flag = RESET;
static volatile uint64_t   rx_time_ns;

/* Deferred BOR (brown-out) notice. Set from the S2-LP IRQ, printed from thread
 * mode by radio_service_events() — printf/HAL_UART_Transmit is blocking and not
 * reentrant, so it must never run in interrupt context. */
static volatile int s2lp_bor_event = 0;

void TIM2_IRQHandler()
{
    // OC event - tx line asserted
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_IT_CC1)) {
        __HAL_TIM_CLEAR_IT(&htim2, TIM_IT_CC1);
        xTxDoneFlag = RESET;
        // Pulse 2ms
        if (TIM2->CCR1 == 50) {
            TIM2->CCR1 = 52;
        }
        else {
            TIM2->CCR1 = 50;
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_SET);
            last_transmit_time_ns = timer_get_time_ns();
        }
        return;
    }
    // OV event 50ms before tx is asserted
    // trigger tx preparation process from thread mode
    prepareTx = 1;
    __HAL_TIM_CLEAR_IT(&htim2, TIM_IT_UPDATE);
}

void init_tx_gpio()
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin              = GPIO_PIN_0;
    GPIO_InitStruct.Mode             = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull             = GPIO_NOPULL;
    GPIO_InitStruct.Speed            = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate        = GPIO_AF2_TIM2;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct2 = {0};
    GPIO_InitStruct2.Pin              = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
    GPIO_InitStruct2.Mode             = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct2.Pull             = GPIO_NOPULL;
    GPIO_InitStruct2.Speed            = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct2);
}

static void radio_tx_timer_init(void)
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 31999;
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 499;
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK) {
        printf("Unable to initialize timer2\n");
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK) {
        printf("Unable to initialize timer2\n");
    }
    HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);

    TIM_OC_InitTypeDef sConfigOC = {0};
    sConfigOC.OCMode             = TIM_OCMODE_TOGGLE;
    sConfigOC.Pulse      = 50; /* Output compare event at count 50 ms after data is prepared. */
    sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_OC_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK) {
        printf("Unable to initialize output compare\n");
    }
    HAL_TIM_OC_Start_IT(&htim2, TIM_CHANNEL_1);
}

void s2lp_irq_handler()
{
    S2LPGpioIrqGetStatus(&xIrqStatus);
    if (xIrqStatus.IRQ_RX_DATA_READY) {
        /* Timestamp as close to reception as possible; thread mode drains the
         * FIFO and re-arms RX (see radio_sniffer_poll). */
        rx_time_ns    = timer_get_time_ns();
        rx_ready_flag = SET;
        BSP_LED_Toggle(LED2); /* onboard LD2 blinks per RX in sniffer mode */
        return;
    }
    if (xIrqStatus.IRQ_RX_DATA_DISC) {
        /* Packet failed CRC/length filtering. Drop it and immediately re-listen
         * — we never surface discarded frames to the console. */
        S2LPCmdStrobeFlushRxFifo();
        S2LPCmdStrobeRx();
        return;
    }
    if (xIrqStatus.IRQ_TX_DATA_SENT) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_RESET);
        pkt_count++;
        xTxDoneFlag = SET;
        BSP_LED_Toggle(LED2); /* onboard LD2 blinks per TX */
        /* Flash green once per second: the radio sends every 500 ms, so flash on
         * every other TX to match the round-second cadence (and blue). */
        if ((pkt_count & 1) == 0) {
            led_green_flash(); /* a radio message was sent */
        }
        led_error_set(0); /* clear any transient error on a good send */
    }
    else if (xIrqStatus.IRQ_BOR) {
        s2lp_bor_event = 1; /* printf deferred to thread mode (see radio_service_events) */
        led_error_set(1);   /* brown-out / power fault */
    }
}

/* Drain deferred radio events. Call from the main loop (thread mode) so their
 * blocking printf can never reenter one already in progress. */
void radio_service_events(void)
{
    if (s2lp_bor_event) {
        s2lp_bor_event = 0;
        printf("Not enough power\r\n");
    }
}

int radio_init(int payload_size)
{
    int nRet = 0;

    /* PA0 OWNERSHIP — READ THIS BEFORE REORDERING:
     * PA0 is physically wired to S2-LP GPIO_0 over the Arduino UNO header.
     * S2915A1_RADIO_Init() configures PA0 as a plain digital GPIO output.
     * We need PA0 = TIM2_CH1 AF so a hardware timer edge autonomously
     * triggers TX with sub-ms jitter. Resolution: let the BSP configure PA0
     * here, then init_tx_gpio() at the end of radio_init() reconfigures PA0
     * to TIM2 AF — last writer wins. DO NOT call init_tx_gpio() before
     * S2915A1_RADIO_Init() or the BSP will clobber the TIM2 AF. */
    if (S2915A1_RADIO_Init() != S2915A1_ERROR_NONE) {
        printf("S2915A1_RADIO_Init failed\r\n");
        led_error_set(1);
        nRet = -1;
    }
    if (S2LP_Init() != S2LP_OK) {
        printf("S2LP_Init failed\r\n");
        led_error_set(1);
        nRet = -1;
    }
    S2915A1_RADIO_EnterShutdown();
    HAL_Delay(10);
    S2915A1_RADIO_ExitShutdown();

    /* Verify the S2LP is responding over SPI. A dead/absent bus reads back all
     * 0x00 or all 0xFF; a live S2-LP reports part number 0x03. */
    uint8_t s2lp_pn  = S2LPGeneralGetDevicePN();
    uint8_t s2lp_ver = S2LPGeneralGetVersion();
    if (!(s2lp_pn == 0x03 && (s2lp_ver != 0x00 && s2lp_ver != 0xFF))) {
        printf("S2LP comm error (pn=0x%02X ver=0x%02X)\r\n", s2lp_pn, s2lp_ver);
        led_error_set(1);
        nRet = -1;
    }

    /* DO NOT call S2915A1_RADIO_EnableTCXO() or
     * S2LP_ManagementIdentificationRFBoard(): both reconfigure PC7 as a
     * TCXO_EN digital output, but PC7 is owned by timecode_init() as
     * TIM22_CH2 input capture for LTC edge detection. The board has no
     * TCXO chip (S2-LP uses its internal XO).
     * ManagementIdentificationRFBoard is especially dangerous because it
     * calls EnableTCXO autonomously when EEPROM byte 0 is 0x00/0xFF. */

    /* S2-LP IRQ wiring. S2915A1_RADIO_Init() already configured PC0 as
     * EXTI input, so we only need GetPin + InterruptCmd here. */
    M2S_GPIO_PIN_IRQ = S2LP_Middleware_GpioGetPin(M2S_GPIO_3);
    S2LPGpioInit(&xGpioIRQ);
    S2LPGpioInit(&xGpioIRQ_tx);
    S2LP_Middleware_GpioInterruptCmd(M2S_GPIO_3, S2LP_IRQ_PRIORITY, 0, ENABLE);

    S2LPRadioInit(&xRadioInit);
    S2LPRadioSetMaxPALevel(S_DISABLE);
    S2LPPktBasicInit(&xBasicInit);

    S2LPGpioIrqDeInit(NULL);
    S2LPGpioIrqConfig(TX_DATA_SENT, S_ENABLE);
    S2LPGpioIrqConfig(BOR, S_ENABLE);

    S2LPPktBasicSetPayloadLength(payload_size);

    S2LPGpioIrqClearStatus();
    init_tx_gpio();        /* PA0 -> TIM2_CH1 AF (see PA0 OWNERSHIP comment above) */
    radio_tx_timer_init(); /* Starts the 500 ms TX cadence on PA0. */
    return nRet;
}

int s2lp_transmit(void *payload, uint16_t len)
{
    /* The board SPI wrapper (S2915A1_SPI_SendRecvWrapper) does an IN-PLACE
     * full-duplex transfer — S2915A1_SPI_SendRecv(pBuff, pBuff, len) — so
     * S2LP_WriteFIFO overwrites the caller's buffer with the S2-LP's MISO
     * bytes. Copy into a scratch buffer first so the caller's payload is never
     * clobbered (otherwise fields not rewritten every TX carry SPI garbage into
     * the next packet). */
    static uint8_t txbuf[128]; /* S2-LP TX FIFO depth */
    if (len > sizeof(txbuf)) {
        return -1;
    }
    memcpy(txbuf, payload, len);

    S2LPCmdStrobeFlushTxFifo();
    /* TX FIFO is 128 bytes; our payload is 32. TX_FIFO_FULL after a single
     * write means SPI dropped data or the chip is in the wrong state. */
    StatusBytes s = S2LP_WriteFIFO((uint8_t)len, txbuf);
    if (s.TX_FIFO_FULL || s.ERROR_LOCK) {
        printf(
            "transmit error (TX_FIFO_FULL=%u ERROR_LOCK=%u MC_STATE=0x%02X)\r\n",
            s.TX_FIFO_FULL,
            s.ERROR_LOCK,
            s.MC_STATE);
        return -1;
    }
    return 0;
}

uint64_t radio_get_next_tx_time_ns()
{
    /* 64-bit read of `last_transmit_time_ns` is non-atomic on M0+ and the
     * value is written from TIM2 ISR — mask IRQs around the read. Save
     * and restore PRIMASK so a hypothetical future caller that already
     * runs with interrupts disabled isn't surprised by a re-enable. */
    uint64_t       next_tx_time_ns;
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    next_tx_time_ns = last_transmit_time_ns + 500000000llu;
    __set_PRIMASK(primask);
    return next_tx_time_ns;
}

void radio_wait_for_ready()
{
    while (!prepareTx) {
    }
}

void radio_clear_ready()
{
    prepareTx = 0;
}

int radio_is_ready(void)
{
    return prepareTx;
}

/**
 * Set the radio center frequency from a channel number (see channels.h).
 * Returns 0 on success, -1 if the channel is invalid or VCO calibration fails.
 */
int radio_set_channel(uint8_t channel)
{
    uint32_t freq = channel_to_freq_hz(channel);
    if (freq == 0u) {
        return -1;
    }

    if (S2LPRadioSetFrequencyBase(freq) != 0u) {
        return -1;
    }

    current_channel = channel;
    return 0;
}

uint8_t radio_get_channel(void)
{
    return current_channel;
}

/*
 * Enable/disable the hardware TX trigger.
 *
 * The S2LP transmits on a GPIO edge from TIM2 CH1 on PA0 (wired to the S2LP
 * GPIO0 TX-command input), so it fires every 500 ms regardless of whether the
 * FIFO was refilled. To actually stop transmitting we park PA0 as a plain GPIO
 * driven low (no edges -> no TX); to resume we restore the TIM2 alternate
 * function. The timer keeps running either way, so the main-loop cadence
 * (prepareTx) is unaffected.
 */
void radio_set_tx_enabled(int enabled)
{
    static int tx_enabled = 1; /* matches init_tx_gpio() default (AF on) */
    if ((enabled != 0) == (tx_enabled != 0)) {
        return; /* no change */
    }

    GPIO_InitTypeDef g = {0};
    g.Pin              = GPIO_PIN_0;
    g.Pull             = GPIO_NOPULL;
    g.Speed            = GPIO_SPEED_FREQ_LOW;

    if (enabled) {
        g.Mode      = GPIO_MODE_AF_PP;
        g.Alternate = GPIO_AF2_TIM2;
        HAL_GPIO_Init(GPIOA, &g);
    }
    else {
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
        g.Mode = GPIO_MODE_OUTPUT_PP;
        HAL_GPIO_Init(GPIOA, &g);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
    }
    tx_enabled = enabled;
}

/* Flush the RX FIFO, clear pending IRQ state, and (re)start single-shot RX. */
static void radio_rx_arm(void)
{
    S2LPCmdStrobeSabort();
    S2LPCmdStrobeFlushRxFifo();
    S2LPGpioIrqClearStatus();
    rx_ready_flag = RESET;
    S2LPCmdStrobeRx();
}

/*
 * Sniffer mode: put the radio into continuous receive on the current channel.
 *
 * Re-masks the S2-LP IRQ line for RX events (packet ready / discarded) instead
 * of the TX_DATA_SENT used by the broadcast path, then arms RX. No RX timeout
 * is configured (radio_init leaves the RX timer disabled), so the radio listens
 * indefinitely. The caller is responsible for parking the TX trigger
 * (radio_set_tx_enabled(0)) so the hardware TIM2->PA0 edge cannot fire a TX
 * while we are receiving.
 */
void radio_sniffer_start(void)
{
    S2LPCmdStrobeSabort();
    S2LPGpioIrqDeInit(NULL);
    S2LPGpioIrqConfig(RX_DATA_READY, S_ENABLE);
    S2LPGpioIrqConfig(RX_DATA_DISC, S_ENABLE);
    S2LPGpioIrqConfig(BOR, S_ENABLE);
    radio_rx_arm();
}

/* Leave sniffer mode: stop receiving and restore the broadcast-path IRQ mask. */
void radio_sniffer_stop(void)
{
    S2LPCmdStrobeSabort();
    S2LPGpioIrqDeInit(NULL);
    S2LPGpioIrqConfig(TX_DATA_SENT, S_ENABLE);
    S2LPGpioIrqConfig(BOR, S_ENABLE);
    S2LPGpioIrqClearStatus();
    rx_ready_flag = RESET;
}

/*
 * Non-blocking: if a packet has been received since the last call, copy it (and
 * its reception timestamp) out and re-arm RX for the next one. Returns 1 when a
 * packet was delivered, 0 otherwise. `len` is clamped to `bufsize`.
 */
int radio_sniffer_poll(uint8_t *buf, uint8_t bufsize, uint8_t *len, uint64_t *rx_time_ns_out)
{
    if (rx_ready_flag != SET) {
        return 0;
    }

    /* 64-bit read of rx_time_ns is non-atomic on M0+ and written from the IRQ;
     * mask around the read and the flag clear. */
    uint64_t       t;
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    t             = rx_time_ns;
    rx_ready_flag = RESET;
    __set_PRIMASK(primask);

    uint16_t rxlen = S2LPPktBasicGetReceivedPktLength();
    uint8_t  n     = (rxlen > bufsize) ? bufsize : (uint8_t)rxlen;
    S2LP_ReadFIFO(n, buf);
    *len            = n;
    *rx_time_ns_out = t;

    radio_rx_arm();
    return 1;
}

void SystemClock_Config(void)
{
    RCC_ClkInitTypeDef       RCC_ClkInitStruct = {0};
    RCC_OscInitTypeDef       RCC_OscInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInit     = {0};

    /* Enable Power Control clock */
    __HAL_RCC_PWR_CLK_ENABLE();

    /* The voltage scaling allows optimizing the power consumption when the device is
    clocked below the maximum system frequency, to update the voltage scaling value
    regarding system frequency refer to product datasheet.  */
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* Enable HSI Oscillator and activate PLL with HSI as source */
    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState            = RCC_HSE_BYPASS;
    RCC_OscInitStruct.HSIState            = RCC_HSI_OFF;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL          = RCC_PLLMUL_8;
    RCC_OscInitStruct.PLL.PLLDIV          = RCC_PLLDIV_2;
    RCC_OscInitStruct.HSICalibrationValue = 0x10;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    /* Select PLL as system clock source and configure the HCLK, PCLK1 and PCLK2
    clocks dividers */
    RCC_ClkInitStruct.ClockType =
        (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2);
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1);

    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART2;
    PeriphClkInit.Usart2ClockSelection = RCC_USART2CLKSOURCE_PCLK1;
    HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit);
}
