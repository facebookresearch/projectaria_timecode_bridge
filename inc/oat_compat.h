/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * EEPROM read/write wrappers over the x-cube-subg2 S2915A1_EEPROM_* API,
 * exposed under the legacy names settings.c calls.
 */
#ifndef _OAT_COMPAT_H_
#define _OAT_COMPAT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* EEPROM persistence backed by the radio daughterboard's onboard SPI
 * EEPROM (8 Kbit = 256 pages of 32 bytes). Returns `len` on success,
 * 0 on failure. */
uint16_t EepromRead(uint32_t address, uint16_t len, uint8_t *buf);
uint16_t EepromWrite(uint32_t address, uint16_t len, uint8_t *buf);

/* Fallback persistence in the STM32L0 on-chip data EEPROM (2 KiB at
 * DATA_EEPROM_BASE, a separate NVM array from the 64 KiB program flash), used
 * when the daughterboard SPI EEPROM is absent/unresponsive. `offset` is a byte
 * offset into the data EEPROM region and must be word-aligned; reads are
 * memory-mapped, writes program word-by-word (the array auto-erases on write).
 * Return `len` on success, 0 on failure/out-of-range. */
uint16_t FlashRead(uint32_t offset, uint16_t len, uint8_t *buf);
uint16_t FlashWrite(uint32_t offset, uint16_t len, const uint8_t *buf);

#ifdef __cplusplus
}
#endif

#endif
