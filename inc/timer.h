/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef _TIMER_H_
#define _TIMER_H_

#include <stdint.h>

void     TIM6_IRQHandler(void);
void     timer_init(void);
uint64_t timer_get_time_ns(void);
uint64_t timer_get_time_us(void);
uint64_t timer_get_time_ticks(void);
#endif
