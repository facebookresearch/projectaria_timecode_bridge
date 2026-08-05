/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    cli.h
 * @brief   Simple non-blocking UART console for runtime configuration.
 *
 * The CLI reads characters from the existing DMA UART RX path
 * (__io_getcharNonBlocking) and never blocks, so it can be polled from the main
 * loop without disturbing transmit timing.
 *
 * Commands:
 *   help / ?            show command list
 *   show / status       show current settings
 *   chan                show current channel + frequency
 *   chan <n>            set channel (0-2, 10-40)
 *   bid                 show broadcaster id
 *   bid <a.b.c.d>       set broadcaster id (IPv4-style dotted decimal)
 *   debug <on|off>      toggle per-packet TX printout (RAM-only)
 *   sniff <on|off>      listen on the channel and dump received packets (RAM-only)
 *   led                 show LED enable states
 *   led tx <on|off>     enable/disable the TX (green) LED (persisted)
 *   led ltc <on|off>    enable/disable the LTC (blue) LED (persisted)
 *   air_delay           show the LTC->air propagation delay (us)
 *   air_delay <us>      set signed LTC->air propagation delay (persisted)
 *
 * The application (main.c) provides the app_* hooks below; the CLI owns only
 * parsing/printing, the application owns policy (deferred radio apply + persist).
 */

#ifndef __TCB_CLI_H
#define __TCB_CLI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- CLI API ---- */

/** Print the banner + initial prompt. Call once after settings are loaded. */
void cli_init(void);

/** Drain pending UART input and process any completed command line. Non-blocking. */
void cli_poll(void);

/* ---- Application interface (implemented by main.c) ---- */

enum app_config_status {
    APP_CONFIG_OK      = 0,
    APP_CONFIG_INVALID = -1,
};

uint8_t app_get_channel(void);
/** Validate and request deferred radio apply. Returns an app_config_status. */
enum app_config_status app_set_channel(uint8_t channel);

void app_get_badd(uint8_t out[4]);
/** Set broadcaster address and persist. Returns 1 if persisted to EEPROM, 0 if
 *  the EEPROM write failed (change still applied in RAM for this session). */
int app_set_badd(const uint8_t in[4]);

int  app_get_debug(void);
void app_set_debug(int on);

/** Sniffer (RX) mode: listen on the current channel and dump received packets
 *  instead of broadcasting. RAM-only, default off. */
int  app_get_sniffer(void);
void app_set_sniffer(int on);

/** TX (green) LED enable. Returns 1 if persisted to EEPROM, 0 if the EEPROM
 *  write failed (change still applied in RAM for this session). */
int app_get_tx_led(void);
int app_set_tx_led(int on);

/** LTC (blue) LED enable. Returns 1 if persisted to EEPROM, 0 if the EEPROM
 *  write failed (change still applied in RAM for this session). */
int app_get_ltc_led(void);
int app_set_ltc_led(int on);

/** Signed LTC-edge → over-the-air-TX propagation delay (microseconds),
 *  subtracted from the broadcast LTC time so receivers see edge time, not
 *  air time. Default `TCB_DEFAULT_AIR_DELAY_US` (see settings.h). Returns 1 if
 *  persisted to EEPROM, 0 if the EEPROM write failed (change still applied in
 *  RAM for this session). */
int32_t app_get_air_delay_us(void);
int     app_set_air_delay_us(int32_t air_delay_us);

#ifdef __cplusplus
}
#endif

#endif /* __TCB_CLI_H */
