/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "cli.h"

#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define OUTPUT_SIZE 512u

static char                   output[OUTPUT_SIZE];
static size_t                 output_len;
static enum app_config_status channel_status;
static uint8_t                requested_channel;
static uint8_t                queued_channel;
static int                    channel_pending;
static int                    radio_retune_status;
static uint8_t                requested_badd[4];
static uint8_t                current_channel = 10u;
static uint8_t                current_badd[4] = {0u, 7u, 237u, 44u};
static int                    debug_on;
static int                    tx_led_on;
static int                    ltc_led_on;
static int32_t                offset_us;

static void reset_output(void)
{
    memset(output, 0, sizeof(output));
    output_len = 0u;
}

static int test_printf(const char *format, ...)
{
    va_list args;
    int     written;

    va_start(args, format);
    written = vsnprintf(output + output_len, sizeof(output) - output_len, format, args);
    va_end(args);

    assert(written >= 0);
    output_len += (size_t)written;
    assert(output_len < sizeof(output));
    return written;
}

#define printf test_printf
#include "../src/cli.c"
#undef printf

uint8_t app_get_channel(void)
{
    return current_channel;
}

enum app_config_status app_set_channel(uint8_t channel)
{
    requested_channel = channel;
    if (channel_status == APP_CONFIG_OK) {
        queued_channel  = channel;
        channel_pending = 1;
    }
    return channel_status;
}

void app_get_badd(uint8_t out[4])
{
    memcpy(out, current_badd, sizeof(current_badd));
}

int app_set_badd(const uint8_t in[4])
{
    memcpy(requested_badd, in, sizeof(requested_badd));
    memcpy(current_badd, in, sizeof(current_badd));
    return 1;
}

int app_get_debug(void)
{
    return debug_on;
}

void app_set_debug(int on)
{
    debug_on = on ? 1 : 0;
}

int app_get_tx_led(void)
{
    return tx_led_on;
}

int app_set_tx_led(int on)
{
    tx_led_on = on ? 1 : 0;
    return 1;
}

int app_get_ltc_led(void)
{
    return ltc_led_on;
}

int app_set_ltc_led(int on)
{
    ltc_led_on = on ? 1 : 0;
    return 1;
}

int32_t app_get_offset_us(void)
{
    return offset_us;
}

void app_set_offset_us(int32_t new_offset_us)
{
    offset_us = new_offset_us;
}

unsigned char __io_getcharNonBlocking(unsigned char *data)
{
    (void)data;
    return 0u;
}

void __io_putchar(char c)
{
    (void)c;
}

static void reset_channel_test_state(void)
{
    requested_channel   = 0u;
    queued_channel      = 0u;
    channel_pending     = 0;
    radio_retune_status = 0;
    current_channel     = 10u;
    channel_status      = APP_CONFIG_OK;
}

static void apply_queued_channel_for_idle_test(void)
{
    if (!channel_pending) {
        return;
    }

    uint8_t channel = queued_channel;
    channel_pending = 0;

    if (radio_retune_status != 0) {
        test_printf("error: radio retune failed for channel %u\r\n", (unsigned)channel);
        return;
    }

    current_channel = channel;
    test_printf(
        "channel set to %u (%lu kHz), saved\r\n",
        (unsigned)channel,
        (unsigned long)(channel_to_freq_hz(channel) / 1000u));
}

static void channel_command_reports_invalid_channel(void)
{
    char arg[] = "5";

    reset_output();
    reset_channel_test_state();
    channel_status = APP_CONFIG_INVALID;

    cmd_chan(arg);

    assert(strstr(output, "error: channel 5 invalid (allowed: 0-2, 10-40)\r\n") != NULL);
}

static void channel_command_queues_valid_channel_for_idle_retune(void)
{
    char arg[] = "12";

    reset_output();
    reset_channel_test_state();

    cmd_chan(arg);

    assert(requested_channel == 12u);
    assert(queued_channel == 12u);
    assert(channel_pending);
    assert(current_channel == 10u);
    assert(strstr(output, "channel 12 (905000 kHz) queued for idle retune\r\n") != NULL);
}

static void queued_channel_applies_on_idle_success(void)
{
    char arg[] = "12";

    reset_output();
    reset_channel_test_state();

    cmd_chan(arg);
    reset_output();
    apply_queued_channel_for_idle_test();

    assert(!channel_pending);
    assert(current_channel == 12u);
    assert(strstr(output, "channel set to 12 (905000 kHz), saved\r\n") != NULL);
}

static void queued_channel_reports_idle_retune_failure_without_changing_channel(void)
{
    char arg[] = "12";

    reset_output();
    reset_channel_test_state();

    cmd_chan(arg);
    reset_output();
    radio_retune_status = -1;
    apply_queued_channel_for_idle_test();

    assert(!channel_pending);
    assert(current_channel == 10u);
    assert(strstr(output, "error: radio retune failed for channel 12\r\n") != NULL);
}

int main(void)
{
    channel_command_reports_invalid_channel();
    channel_command_queues_valid_channel_for_idle_retune();
    queued_channel_applies_on_idle_success();
    queued_channel_reports_idle_retune_failure_without_changing_channel();
    puts("cli_test: PASS");
    return 0;
}
