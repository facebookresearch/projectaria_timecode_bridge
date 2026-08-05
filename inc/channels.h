/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    channels.h
 * @brief   SubGHz channel number to center-frequency mapping.
 *
 * Channel/frequency plan:
 *   ETSI L-band : ch 0..2   -> 865600 + ch*800        kHz
 *   reserved    : ch 3..9   -> invalid (not user exposed)
 *   FCC band    : ch 10..40 -> 903400 + (ch-10)*800   kHz
 *
 * The mapping is the single source of truth for channel <-> frequency. It drives
 * S2LPRadioSetFrequencyBase() (see radio_set_channel in radio.c).
 */

#ifndef __TCB_CHANNELS_H
#define __TCB_CHANNELS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ETSI L-band group */
#define CHAN_ETSI_MIN     0u
#define CHAN_ETSI_MAX     2u
#define CHAN_ETSI_BASE_HZ 865600000u

/* FCC band group */
#define CHAN_FCC_MIN     10u
#define CHAN_FCC_MAX     40u
#define CHAN_FCC_BASE_HZ 903400000u

/* Channel spacing within each group */
#define CHAN_SPACING_HZ 800000u

/* Sentinel meaning "no channel configured yet". Chosen outside every valid band
 * group so channel_is_valid() rejects it; the radio stays parked until the user
 * sets a channel (or a valid one is restored from EEPROM). */
#define CHAN_UNSET 0xFFu

/**
 * @brief  Test whether a channel number is valid (within an allowed band group).
 * @param  ch channel number.
 * @retval 1 if valid, 0 otherwise.
 */
static inline uint8_t channel_is_valid(uint8_t ch)
{
    if (ch <= CHAN_ETSI_MAX) {
        return 1;
    }
    if (ch >= CHAN_FCC_MIN && ch <= CHAN_FCC_MAX) {
        return 1;
    }
    return 0;
}

/**
 * @brief  Map a channel number to its center frequency in Hz.
 * @param  ch channel number.
 * @retval Center frequency in Hz, or 0 if the channel is invalid.
 */
static inline uint32_t channel_to_freq_hz(uint8_t ch)
{
    if (ch <= CHAN_ETSI_MAX) {
        return CHAN_ETSI_BASE_HZ + (uint32_t)ch * CHAN_SPACING_HZ;
    }
    if (ch >= CHAN_FCC_MIN && ch <= CHAN_FCC_MAX) {
        return CHAN_FCC_BASE_HZ + (uint32_t)(ch - CHAN_FCC_MIN) * CHAN_SPACING_HZ;
    }
    return 0u;
}

#ifdef __cplusplus
}
#endif

#endif /* __TCB_CHANNELS_H */
