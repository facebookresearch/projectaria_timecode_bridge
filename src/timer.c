/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "timer.h"
#include <cube_hal.h>
#include <stdio.h>

static TIM_HandleTypeDef htim6;

static volatile uint32_t hi_timer = 0;

// This should be the highest priority
void TIM6_IRQHandler()
{
    __HAL_TIM_CLEAR_IT(&htim6, TIM_IT_UPDATE);
    hi_timer++;
}

void timer_init()
{
    TIM_ClockConfigTypeDef  sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig      = {0};

    __HAL_RCC_TIM6_CLK_ENABLE();

    htim6.Instance               = TIM6;
    htim6.Init.Prescaler         = 0;
    htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim6.Init.Period            = 0xFFFF;
    htim6.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;         /* No clock division */
    htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE; /* Disable auto-reload preload */
    if (HAL_TIM_Base_Init(&htim6) != HAL_OK) {
        printf("Unable to initialize timer6\n");
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim6, &sClockSourceConfig) != HAL_OK) {
        printf("Unable to initialize timer6\n");
    }
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK) {
        printf("Unable to initialize timer6\n");
    }

    HAL_NVIC_SetPriority(TIM6_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM6_IRQn);

    HAL_TIM_Base_Start_IT(&htim6);
}

static int over_flow_events = 0;

uint64_t timer_get_time_ticks(void)
{
    uint32_t hi = hi_timer;
    uint32_t lo = TIM6->CNT;

    // check for overflow
    if (hi != hi_timer) {
        hi = hi_timer;
        lo = TIM6->CNT;
        ++over_flow_events;
    }
    uint64_t ticks = ((uint64_t)hi << 16) + lo;
    return ticks;
}

uint64_t timer_get_time_ns(void)
{
    volatile uint64_t ticks         = timer_get_time_ticks();
    uint64_t          sys_clock_mhz = SystemCoreClock / 1000000;
    uint64_t          r_ns          = (1000ull * ticks / sys_clock_mhz);
    return r_ns;
}
