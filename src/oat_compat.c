/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * See inc/oat_compat.h for rationale.
 */
#include "oat_compat.h"
#include "s2915a1.h"

#include <cube_hal.h>
#include <string.h>

/* Lazy-init on first access so settings.c can be called from main() before
 * radio_init() has brought up the SPI bus. Not ISR-safe. */
static void eeprom_ensure_init(void)
{
    static int initialized = 0;
    if (!initialized) {
        S2915A1_EEPROM_Init(0);
        initialized = 1;
    }
}

/* M95-style EEPROM on the S2915A1 daughterboard: 256 pages × 32 bytes =
 * 8 KiB. Bounds-check both the page size (writes larger than a page wrap
 * inside the page) AND the device address space (BSP truncates address to
 * uint16_t — accesses past 0x2000 wrap to low addresses). */
#define EEPROM_PAGE_SIZE   32u
#define EEPROM_DEVICE_SIZE 0x2000u /* 8 KiB */

uint16_t EepromRead(uint32_t address, uint16_t len, uint8_t *buf)
{
    if (len == 0 || len > EEPROM_PAGE_SIZE || address + len > EEPROM_DEVICE_SIZE) {
        return 0;
    }
    eeprom_ensure_init();
    if (S2915A1_EEPROM_ReadPage(0, (uint16_t)address, len, buf) == S2915A1_ERROR_NONE) {
        return len;
    }
    /* Zero the buffer on SPI error so the caller's magic/CRC check fails
     * cleanly and falls back to defaults. */
    memset(buf, 0, len);
    return 0;
}

uint16_t EepromWrite(uint32_t address, uint16_t len, uint8_t *buf)
{
    if (len == 0 || len > EEPROM_PAGE_SIZE || address + len > EEPROM_DEVICE_SIZE) {
        return 0;
    }
    eeprom_ensure_init();
    if (S2915A1_EEPROM_WritePage(0, (uint16_t)address, len, buf) == S2915A1_ERROR_NONE) {
        return len;
    }
    return 0;
}

/* STM32L0 on-chip data EEPROM: 2 KiB at DATA_EEPROM_BASE (0x08080000). */
#define DATA_EEPROM_SIZE 0x800u

uint16_t FlashRead(uint32_t offset, uint16_t len, uint8_t *buf)
{
    if (len == 0 || offset + len > DATA_EEPROM_SIZE) {
        return 0;
    }
    /* Data EEPROM is memory-mapped for reads. */
    memcpy(buf, (const void *)(DATA_EEPROM_BASE + offset), len);
    return len;
}

uint16_t FlashWrite(uint32_t offset, uint16_t len, const uint8_t *buf)
{
    /* Word-programmed, so the region must be word-aligned and sized. */
    if (len == 0 || (offset & 0x3u) != 0u || offset + len > DATA_EEPROM_SIZE) {
        return 0;
    }
    if (HAL_FLASHEx_DATAEEPROM_Unlock() != HAL_OK) {
        return 0;
    }

    uint16_t ok      = 1;
    uint16_t n_words = (uint16_t)((len + 3u) / 4u);
    for (uint16_t w = 0; w < n_words; ++w) {
        uint16_t base = (uint16_t)(w * 4u);
        uint32_t word = 0u;
        /* Little-endian pack; zero-pad a short final word. */
        for (uint16_t b = 0; b < 4u && (base + b) < len; ++b) {
            word |= (uint32_t)buf[base + b] << (8u * b);
        }
        if (HAL_FLASHEx_DATAEEPROM_Program(
                FLASH_TYPEPROGRAMDATA_WORD, DATA_EEPROM_BASE + offset + base, word) != HAL_OK) {
            ok = 0;
            break;
        }
    }

    /* HAL_FLASHEx_DATAEEPROM_Program returns before the last word finishes;
     * wait for the NVM to go idle before locking and reading back. */
    while ((FLASH->SR & FLASH_SR_BSY) != 0u) {
    }
    HAL_FLASHEx_DATAEEPROM_Lock();
    return ok ? len : 0;
}
