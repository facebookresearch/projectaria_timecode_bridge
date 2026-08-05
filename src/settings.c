/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    settings.c
 * @brief   Persistent CLI settings. Primary store is the radio daughterboard
 *          SPI EEPROM; when that is absent/unresponsive, settings fall back to
 *          the STM32L0 on-chip data EEPROM (see FlashRead/FlashWrite).
 */

#include "settings.h"
#include "channels.h"
#include "oat_compat.h"

#include <stdio.h>
#include <string.h>

/* Simple additive checksum over the bytes preceding the crc field. */
static uint32_t settings_crc(const tcb_settings_t *s)
{
    const uint8_t *p   = (const uint8_t *)s;
    size_t         n   = sizeof(tcb_settings_t) - sizeof(s->crc);
    uint32_t       acc = 0x1234abcdu;
    for (size_t i = 0; i < n; ++i) {
        acc = (acc * 31u) + p[i];
    }
    return acc;
}

void settings_defaults(tcb_settings_t *s)
{
    memset(s, 0, sizeof(*s));
    s->magic   = TCB_SETTINGS_MAGIC;
    s->channel = CHAN_UNSET;
    /* badd left zeroed (0.0.0.0 == unset); main() assigns a random id on first
     * boot without one — see generate_random_badd(). */
    s->led_blue     = TCB_DEFAULT_LED_BLUE;
    s->led_green    = TCB_DEFAULT_LED_GREEN;
    s->air_delay_us = TCB_DEFAULT_AIR_DELAY_US;
    s->crc          = settings_crc(s);
}

static int settings_blob_valid(const tcb_settings_t *s)
{
    return s->magic == TCB_SETTINGS_MAGIC && s->crc == settings_crc(s);
}

/* Classify a failed daughterboard-EEPROM read from its raw magic: all-0x00
 * means the chip is not answering on SPI (absent/dead — a present-but-blank M95
 * reads back all-0xFF), all-0xFF is a blank chip, anything else is a
 * corrupt/stale blob. */
static const char *eeprom_hint(uint32_t magic)
{
    if (magic == 0x00000000u) {
        return "EEPROM not responding";
    }
    if (magic == 0xFFFFFFFFu) {
        return "EEPROM blank";
    }
    return "corrupt/stale blob";
}

void settings_load(tcb_settings_t *out)
{
    /* Prefer the daughterboard SPI EEPROM. */
    tcb_settings_t ee;
    EepromRead(TCB_SETTINGS_EEPROM_ADDR, sizeof(ee), (uint8_t *)&ee);
    if (settings_blob_valid(&ee)) {
        *out = ee;
        return;
    }

    /* No valid EEPROM blob — fall back to the STM32L0 on-chip data EEPROM. */
    tcb_settings_t fl;
    FlashRead(TCB_SETTINGS_FLASH_OFFSET, sizeof(fl), (uint8_t *)&fl);
    if (settings_blob_valid(&fl)) {
        *out = fl;
        printf(
            "settings: EEPROM unavailable (magic=0x%08lX, %s); loaded from internal flash\r\n",
            (unsigned long)ee.magic,
            eeprom_hint(ee.magic));
        return;
    }

    /* Neither store has a valid blob — surface it and use compiled defaults. */
    printf(
        "settings: no valid blob in EEPROM (magic=0x%08lX, %s) or internal flash, using defaults\r\n",
        (unsigned long)ee.magic,
        eeprom_hint(ee.magic));
    settings_defaults(out);
}

int settings_save(tcb_settings_t *in)
{
    in->magic = TCB_SETTINGS_MAGIC;
    in->crc   = settings_crc(in);

    /* Prefer the daughterboard SPI EEPROM. Its write path ACKs unconditionally,
     * so a missing/unresponsive chip reports success while nothing persists —
     * read the blob back and confirm it matches before trusting it. */
    tcb_settings_t rb;
    if (EepromWrite(TCB_SETTINGS_EEPROM_ADDR, sizeof(*in), (uint8_t *)in) == sizeof(*in) &&
        EepromRead(TCB_SETTINGS_EEPROM_ADDR, sizeof(rb), (uint8_t *)&rb) == sizeof(rb) &&
        memcmp(&rb, in, sizeof(rb)) == 0) {
        return (int)sizeof(*in);
    }

    /* EEPROM absent/unresponsive — persist to the on-chip data EEPROM instead,
     * likewise verified by read-back. */
    if (FlashWrite(TCB_SETTINGS_FLASH_OFFSET, sizeof(*in), (const uint8_t *)in) == sizeof(*in) &&
        FlashRead(TCB_SETTINGS_FLASH_OFFSET, sizeof(rb), (uint8_t *)&rb) == sizeof(rb) &&
        memcmp(&rb, in, sizeof(rb)) == 0) {
        return (int)sizeof(*in);
    }

    return 0;
}
