/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    settings.h
 * @brief   Persistent CLI settings (channel + broadcaster ID) stored in the
 *          radio daughterboard EEPROM.
 *
 * Settings are stored in an unused high page (page 255, address 0x1FE0), well
 * clear of the factory calibration data in the low pages. A magic value and a
 * checksum guard against uninitialized/garbage reads.
 *
 * Note: the debug-print flag is intentionally NOT persisted; it is a RAM-only
 * runtime flag owned by main.c.
 */

#ifndef __TCB_SETTINGS_H
#define __TCB_SETTINGS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* EEPROM location for the settings blob (page 255, unused by factory data). */
#define TCB_SETTINGS_EEPROM_ADDR 0x1FE0u

/* Fallback location in the STM32L0 on-chip data EEPROM (byte offset from
 * DATA_EEPROM_BASE), used when the daughterboard SPI EEPROM is unavailable.
 * Word-aligned; see FlashRead/FlashWrite in oat_compat.h. */
#define TCB_SETTINGS_FLASH_OFFSET 0x0u

/* Magic identifying a valid settings blob ('T''C''B''5'). Bumped whenever
 * the blob layout changes; old blobs are treated as invalid so defaults
 * apply. */
#define TCB_SETTINGS_MAGIC 0x54434235u

/* Compiled defaults. Note: there is intentionally no default channel or
 * broadcaster id. A fresh device boots with the channel unset (CHAN_UNSET,
 * radio parked) and the broadcaster id unset (0.0.0.0); main() assigns a random
 * broadcaster id on the first boot without one and persists it, so each bridge
 * gets a unique id instead of sharing a hard-coded one. */
#define TCB_DEFAULT_LED_BLUE  1u /* LTC (blue) LED enabled by default */
#define TCB_DEFAULT_LED_GREEN 0u /* TX (green) LED disabled by default */
/* Default LTC-edge → over-the-air TX propagation delay (signed
 * microseconds, subtracted from the payload timestamp so receivers see LTC
 * edge time, not air time). Covers capture latency + TIM2 OC offset +
 * S2-LP fill/transmit pipeline. Tunable per board via the `air_delay`
 * CLI command. */
#define TCB_DEFAULT_AIR_DELAY_US 10314

/* Persisted settings blob. MUST stay <= 32 bytes so it fits in one EEPROM
 * page — the daughterboard SPI EEPROM auto-wraps writes within a page,
 * silently corrupting data that crosses a page boundary. */
typedef struct __attribute__((packed)) {
    uint32_t magic;        /* TCB_SETTINGS_MAGIC when valid */
    uint8_t  channel;      /* radio channel number */
    uint8_t  badd[4];      /* broadcaster address */
    uint8_t  led_blue;     /* LTC (blue) LED enable */
    uint8_t  led_green;    /* TX (green) LED enable */
    uint8_t  rsvd;         /* reserved / padding */
    int32_t  air_delay_us; /* signed LTC-to-air propagation delay (us),
                              subtracted from broadcast LTC time */
    uint32_t crc;          /* checksum over all preceding bytes */
} tcb_settings_t;

_Static_assert(
    sizeof(tcb_settings_t) <= 32,
    "tcb_settings_t must fit in one EEPROM page (32 bytes) — see EepromWrite "
    "wrap-around behavior in src/oat_compat.c");

/**
 * @brief  Fill a settings struct with compiled defaults.
 */
void settings_defaults(tcb_settings_t *s);

/**
 * @brief  Load settings from EEPROM. On invalid magic/crc, fills defaults.
 * @param  out destination struct (always populated).
 */
void settings_load(tcb_settings_t *out);

/**
 * @brief  Persist settings to EEPROM (recomputes crc before writing).
 * @param  in settings to store.
 * @retval Number of bytes written (sizeof(tcb_settings_t)) on success, 0 on
 *         failure. Note the non-standard "0 == failure" convention is
 *         inherited from the underlying `EepromWrite` API.
 */
int settings_save(tcb_settings_t *in);

#ifdef __cplusplus
}
#endif

#endif /* __TCB_SETTINGS_H */
