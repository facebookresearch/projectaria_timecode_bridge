/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef JOBS_SYSTEM_TIMECODE_H_
#define JOBS_SYSTEM_TIMECODE_H_

#include <stdbool.h>
#include "utilities.h"

typedef struct {
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
    uint8_t  frame;
    uint8_t  subframe;
    uint64_t read_time_us;
} Timecode;

typedef union {
    uint32_t timecode;
    uint8_t  buffer[4];
} PACKED_TIMECODE;

#define TIMECODE_ID              255
#define TIMECODE_TRIGGER_FREQ    10
#define TIMECODE_START_PERIOD_US ((MICROSECONDS_PER_SECOND / TIMECODE_TRIGGER_FREQ) - 1)
#define TIMECODE_STREAM_ID       0x1C

#define TIMECODE_FPS 30    // logic not validated with anything other than 30.

extern bool     Timecode_IsEnabled(void);
extern void     Timecode_Initialize(void);
extern void     Timecode_IncrementTimecode(void);
extern void     Timecode_OnInputRisingFallingEdge();
extern uint32_t Timecode_GetCurrentPackedTimecode(void);

uint64_t timecode_get_time_us(void);
uint64_t timecode_get_time_ns(uint64_t *read_time);
void     timecode_get(int *h, int *m, int *s, int *f, uint64_t *offset);
void     timecode_init(void);

/**
 * @brief  Whether LTC has been received within the given window.
 * @param  timeout_ns max age (ns) of the last decoded LTC frame.
 * @retval true if at least one LTC frame was decoded within timeout_ns;
 *         false if none ever, or the last one is older than timeout_ns.
 */
bool timecode_is_active(uint64_t timeout_ns);

/**
 * @brief  Whether a real, broadcastable timecode has been latched yet.
 *
 * `timecode_is_active()` turns true on the first decoded LTC edge, but the
 * broadcast timestamp (`timecode_get_time_ns`) is not populated until a full
 * round-second frame has been captured. Until then it reads back as zero, so
 * transmitting produces packets with an invalid (seconds == 0) timestamp. Gate
 * TX on this in addition to `timecode_is_active()`.
 *
 * @retval true once a valid round-second timecode has been captured since boot;
 *         false before the first one (e.g. right after a reset/brown-out).
 */
bool timecode_has_time(void);

#endif /* JOBS_SYSTEM_TIMECODE_H_ */
