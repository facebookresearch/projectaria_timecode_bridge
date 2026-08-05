/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    s2lp_configuration.h
 * @brief   S2-LP radio and packet configuration constants for this project.
 *          Values are chosen for US ISM 902-928 MHz band operation with
 *          250 kbps 2-FSK modulation and a 4-byte sync word.
 */

#ifndef __S2LP_CONFIGURATION_H
#define __S2LP_CONFIGURATION_H

#define USE_HIGH_BAND
// #define USE_MIDDLE_BAND

#ifdef __cplusplus
extern "C" {
#endif

/*  Radio configuration parameters  */
#define BASE_FREQUENCY    903400000
#define MODULATION_SELECT MOD_2FSK
#define DATARATE          250000
#define FREQ_DEVIATION    150000
#define BANDWIDTH         625000

#define POWER_DBM 0

/*  Packet configuration parameters  */
#define PREAMBLE_LENGTH       PREAMBLE_BYTE(4)
#define SYNC_LENGTH           SYNC_BYTE(4)
#define SYNC_WORD             0x88888888
#define VARIABLE_LENGTH       S_DISABLE
#define EXTENDED_LENGTH_FIELD S_DISABLE
#define CRC_MODE              PKT_CRC_MODE_32BITS
#define EN_ADDRESS            S_DISABLE
#define EN_FEC                S_ENABLE
#define EN_WHITENING          S_ENABLE

/* Wake Up timer in ms for LDC mode */
#define WAKEUP_TIMER 100

/* The preamble length is defined as bit pairs (chip sequence).
 * Accepted values are in range from 1 to 1024 chip sequence.
 * Here below the operation to convert bytes in chip sequence.
 */
#define PREAMBLE_BYTE(v) (4 * v)
#define SYNC_BYTE(v)     (8 * v)

#ifdef __cplusplus
}
#endif

#endif /* __S2LP_CONFIGURATION_H */
