/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <stdint.h>
#include <iso646.h>
#include <cmsis_gcc.h>
#include <cube_hal.h>
#include <stdio.h>
#include "timer.h"
#include "timecode.h"
#include "leds.h"

#ifndef ALIGNED
#define ALIGNED __attribute__((aligned(4)))
#endif

#define ONE_TIME_MIN 150    // 417us/2 = 208us
#if 0
#define ONE_TIME_MAX  280    // 521us/2 = 260us
#define ZERO_TIME_MIN 340    // 30 FPS * 80 bits = 2400Hz, 1E6/2400Hz = 417us
#else
#define ZERO_TIME_MIN 312    // 416.6us*0.75=312.5us midpoint between 1 and 0
#endif
#define ZERO_TIME_MAX 600    // 24 FPS * 80 bits = 1920Hz, 1E6/1920Hz = 521us

#define END_DATA_POSITION  63
#define END_SYNC_POSITION  77
#define END_SMPTE_POSITION 80

static volatile uint64_t s_timecode_prev_edge_timeUs    = 0;
static volatile uint64_t s_timecode_edge_timeUs         = 0;
static volatile uint64_t s_timecode_prev_edge_timeTicks = 0;
static volatile uint64_t s_timecode_edge_timeTicks      = 0;

static volatile uint32_t s_bit_time       = 0;
static volatile uint32_t s_total_bits     = 0;
static volatile bool     s_ones_bit_count = false;
static volatile uint32_t s_current_bit    = 0;
static volatile uint32_t s_sync_count     = 0;
static volatile bool     s_timecode_sync  = false;
static volatile bool     s_timecode_valid = false;

static volatile uint8_t s_timecode_bits[8] ALIGNED;
static volatile bool    s_is_drop_frame_flag_set = false;

static volatile bool s_timecode_available  = false;
static volatile bool s_is_timecode_enabled = false;

static volatile uint64_t s_last_read_timecode_timeUs = 0;
static volatile uint64_t s_last_ltc_rx_ns            = 0;
static volatile bool     s_ltc_ever_seen             = false;
static volatile bool     s_have_broadcast_time       = false;
static volatile Timecode s_last_read_next            = {0};
static volatile Timecode s_last_read_timecode        = {0};
static volatile Timecode s_cur_timecode              = {0};
static const Timecode    tc_zero                     = {0};

static volatile uint32_t s_cur_packed_timecode = 0;

static volatile bool     trigger_smpte_sequence_completed = false;
static volatile uint64_t smpte_last_us                    = 0;

static void              Timecode_Pack_And_Broadcast(void);
static bool              tc_valid(const volatile Timecode *tc);
static bool              tc_equal(const volatile Timecode *tc1, const volatile Timecode *tc2);
static void              tc_copy(volatile Timecode *dst, const volatile Timecode *src);
static void              tc_next(volatile Timecode *next, const volatile Timecode *prev);
static volatile Timecode last_zero_frame_timecode;

static TIM_HandleTypeDef htim22;

static void Timecode_Pack_And_Broadcast(void)
{
    if (s_last_read_timecode.frame == 0 || s_last_read_timecode.frame == 15) {
        last_zero_frame_timecode = s_last_read_timecode;
        /* A real round-second timecode is now latched; the broadcast timestamp
         * (timecode_get_time_ns) reads from it, so it is finally safe to TX. */
        s_have_broadcast_time = true;
    }
}

/**
 * Return true if Timecode is valid
 *
 * @param[in]: tc: Pointer to Timecode
 *
 * @return: true if Timecode valid
 *          false if Timecode not valid
 */
static bool tc_valid(const volatile Timecode *tc)
{
    return (tc->hour < 24) && (tc->minute < 60) && (tc->second < 60) &&
        (tc->frame < TIMECODE_FPS) && (tc->subframe == 0);
}

/**
 * Return true if Timecodes are equal
 *
 * @param[in]: tc1: Pointer to first Timecode to compare
 *
 * @param[in]: tc2: Pointer to second Timecode to compare
 *
 * @return: true if Timecodes equal
 &          false if Timecodes not equal
 */
static bool tc_equal(const volatile Timecode *tc1, const volatile Timecode *tc2)
{
    /* Avoid alignment issues by comparing each field */
    return (tc1->hour == tc2->hour) && (tc1->minute == tc2->minute) &&
        (tc1->second == tc2->second) && (tc1->frame == tc2->frame) &&
        (tc1->subframe == tc2->subframe);
}

/**
 * Copy Timecode
 *
 * @param[out]: dst: Pointer to Timecode to copy to
 *
 * @param[in]: src: Pointer to Timecode to copy from
 */
static void tc_copy(volatile Timecode *dst, const volatile Timecode *src)
{
    /* Avoid alignment issues by copying each field */
    dst->hour         = src->hour;
    dst->minute       = src->minute;
    dst->second       = src->second;
    dst->frame        = src->frame;
    dst->subframe     = src->subframe;
    dst->read_time_us = src->read_time_us;
}

/**
 * Generate next Timecode
 *
 * @param[out]: next: Pointer to Timecode to return next Timecode value in
 *
 * @param[in]: prev: Pointer to Timecode to generate next Timecode for
 */
static void tc_next(volatile Timecode *next, const volatile Timecode *prev)
{
    tc_copy(next, prev);
    next->frame++;
    if ((next->frame % TIMECODE_FPS) == 0) {
        next->frame = 0;
        next->second++;
        if ((next->second % 60) == 0) {
            next->second = 0;
            next->minute++;
            if ((next->minute % 60) == 0) {
                next->minute = 0;
                next->hour++;
                if ((next->hour % 24) == 0) {
                    next->hour = 0;
                }
            }
        }
    }
}

int     dt_ticks[256] = {0};
uint8_t idx           = 0;

static uint32_t ticks_to_ns(uint32_t ticks)
{
    return (125 * ticks) >> 2;
}

/**
 * Handle SMPTE timecode rising/falling edge events
 *
 * Caveat: This is called from HAL_GPIO_EXTI_IRQHandler, so it should be treated
 * as executing in interrupt context, e.g. no debug printfs!
 *
 */
void Timecode_OnInputRisingFallingEdge()
{
    //    __disable_irq();
    uint32_t ts_cap = TIM22->CCR2;
    // Current value
    uint32_t ts_now           = TIM22->CNT;
    uint64_t ts_global_now_ns = timer_get_time_ns();
    //    __enable_irq();

    int32_t dt;
    if (ts_now > ts_cap) {
        dt = ts_now - ts_cap;
    }
    else {
        dt = ts_now + 0x10000 - ts_cap;
    }

    uint32_t dt_ns         = ticks_to_ns(dt);
    dt_ticks[idx++]        = dt;
    s_timecode_edge_timeUs = ts_global_now_ns - dt_ns;

    s_bit_time = (uint32_t)((s_timecode_edge_timeUs - s_timecode_prev_edge_timeUs) / 1000);

    if (s_timecode_edge_timeTicks < s_timecode_prev_edge_timeTicks) {
        //        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
        return;
    }

    s_timecode_prev_edge_timeTicks = s_timecode_edge_timeTicks;

    if ((s_bit_time < ONE_TIME_MIN) || (s_bit_time > ZERO_TIME_MAX)) {
        s_total_bits = 0;
        //        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_9);
    }
    else {
        /* This is the first bit after a successful SMPTE timecode was read */
        if (trigger_smpte_sequence_completed) {
            trigger_smpte_sequence_completed = false;
            smpte_last_us                    = s_timecode_edge_timeUs;
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        }

        if (s_ones_bit_count) {
            s_ones_bit_count = false;
        }
        else {
            if (s_bit_time > ZERO_TIME_MIN) {
                s_current_bit = 0;
                s_sync_count  = 0;
            }
            else {
                s_current_bit    = 1;
                s_ones_bit_count = true;
                s_sync_count++;

                if (s_sync_count == 12) {
                    s_sync_count    = 0;
                    s_timecode_sync = true;
                    s_total_bits    = END_SYNC_POSITION;
                }
            }

            if (s_total_bits <= END_DATA_POSITION) {
                s_timecode_bits[0] = s_timecode_bits[0] >> 1;

                for (int n = 1; n < 8; n++) {
                    if (s_timecode_bits[n] & 1) {
                        s_timecode_bits[n - 1] |= (uint8_t)0x80;
                    }
                    s_timecode_bits[n] = s_timecode_bits[n] >> 1;
                }

                if (s_current_bit == 1) {
                    s_timecode_bits[7] |= (uint8_t)0x80;
                }
            }

            s_total_bits++;
        }

        //        if(s_ones_bit_count) {
        //        	return;
        //        }

        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, s_current_bit ? GPIO_PIN_SET : GPIO_PIN_RESET);

        if (s_total_bits == END_SMPTE_POSITION) {
            s_total_bits = 0;

            if (s_timecode_sync) {
                s_timecode_sync  = false;
                s_timecode_valid = true;
            }
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
        }

        if (s_timecode_valid) {
            s_timecode_valid                  = false;
            s_last_ltc_rx_ns                  = timer_get_time_ns(); /* LTC liveness */
            s_ltc_ever_seen                   = true;
            s_last_read_timecode.read_time_us = smpte_last_us;    // s_timecode_edge_timeUs;

            s_is_drop_frame_flag_set = (s_timecode_bits[1] & (1 << 2));

            const uint8_t u8_3   = (uint8_t)0x03u;
            const uint8_t u8_10  = (uint8_t)10u;
            const uint8_t u8_0xf = (uint8_t)0xfu;

            {
                const uint8_t u8_timecode_bits_0        = (s_timecode_bits[0] & u8_0xf);
                const uint8_t u8_timecode_bits_1        = (s_timecode_bits[1] & u8_3);
                const uint8_t u8_timecode_bits_1_scaled = (u8_timecode_bits_1 * ((uint8_t)u8_10));

                s_last_read_timecode.frame =
                    ((u8_timecode_bits_1_scaled) + ((uint8_t)u8_timecode_bits_0));
            }

            /* Flash blue once per round second (frame 0), i.e. the broadcast tick. */
            if (s_last_read_timecode.frame == 0) {
                led_blue_flash();
            }

            const uint8_t u8_7 = (uint8_t)0x07u;

            {
                const uint8_t u8_timecode_bits_2        = (s_timecode_bits[2] & u8_0xf);
                const uint8_t u8_timecode_bits_3        = (s_timecode_bits[3] & u8_7);
                const uint8_t u8_timecode_bits_3_scaled = (u8_timecode_bits_3 * ((uint8_t)u8_10));

                s_last_read_timecode.second = (u8_timecode_bits_3_scaled + u8_timecode_bits_2);
            }

            {
                const uint8_t u8_timecode_bits_4        = (s_timecode_bits[4] & u8_0xf);
                const uint8_t u8_timecode_bits_5        = (s_timecode_bits[5] & u8_7);
                const uint8_t u8_timecode_bits_5_scaled = (u8_timecode_bits_5 * ((uint8_t)u8_10));

                s_last_read_timecode.minute = (u8_timecode_bits_5_scaled + u8_timecode_bits_4);
            }

            {
                const uint8_t u8_timecode_bits_6        = (s_timecode_bits[6] & u8_0xf);
                const uint8_t u8_timecode_bits_7        = (s_timecode_bits[7] & u8_3);
                const uint8_t u8_timecode_bits_7_scaled = (u8_timecode_bits_7 * ((uint8_t)u8_10));

                s_last_read_timecode.hour = (u8_timecode_bits_7_scaled + u8_timecode_bits_6);
            }

            if (s_timecode_available) {
                /* Give precedence to successor to last decoded timecode
                 * over successor to last sent possibly synthesized timecode. */
                if (tc_equal(&s_last_read_next, &s_last_read_timecode)) {
                    tc_copy(&s_cur_timecode, &s_last_read_next);
                }
                else {
                    tc_next(&s_cur_timecode, &s_cur_timecode);
                    if (!tc_equal(&s_cur_timecode, &s_last_read_timecode)) {
                        /* Check for dropped timecode */
                        Timecode next;
                        tc_next(&next, &s_cur_timecode);
                        if (tc_equal(&next, &s_last_read_timecode)) {
                            /* Timecode was dropped, use next timecode */
                            tc_copy(&s_cur_timecode, &next);
                        }
                    }
                }
                trigger_smpte_sequence_completed = true;
                s_last_read_timecode_timeUs      = s_timecode_edge_timeUs;
                s_is_timecode_enabled            = true;
                Timecode_Pack_And_Broadcast();
            }
            else if (
                tc_valid(&s_last_read_timecode) &&
                tc_equal(&s_last_read_next, &s_last_read_timecode) &&
                !tc_equal(&s_last_read_next, &tc_zero)) {
                /* First consecutive valid timecode seen */
                tc_copy(&s_cur_timecode, &s_last_read_timecode);
                s_timecode_available = true;
            }
            tc_next(&s_last_read_next, &s_last_read_timecode);
        }
    }

    s_timecode_prev_edge_timeUs = s_timecode_edge_timeUs;
    return;
}

uint64_t timecode_get_time_ns(uint64_t *read_time_ns)
{
    __disable_irq();
    uint64_t time_ns = last_zero_frame_timecode.hour * 3600000000000ull;
    time_ns += (last_zero_frame_timecode.minute * 60000000000ull);
    time_ns += (last_zero_frame_timecode.second * 1000000000ull);
    time_ns += (last_zero_frame_timecode.frame * 100000000ull / 3);
    *read_time_ns = last_zero_frame_timecode.read_time_us;
    __enable_irq();
    return time_ns;
}

void timecode_get(int *h, int *m, int *s, int *f, uint64_t *read_time)
{
    __disable_irq();
    *h         = last_zero_frame_timecode.hour;
    *m         = last_zero_frame_timecode.minute;
    *s         = last_zero_frame_timecode.second;
    *f         = last_zero_frame_timecode.frame;
    *read_time = last_zero_frame_timecode.read_time_us;
    __enable_irq();
}

bool timecode_has_time(void)
{
    /* Single-byte read is atomic on Cortex-M0+; no IRQ masking needed. */
    return s_have_broadcast_time;
}

bool timecode_is_active(uint64_t timeout_ns)
{
    __disable_irq();
    bool     ever = s_ltc_ever_seen;
    uint64_t last = s_last_ltc_rx_ns;
    __enable_irq();

    if (!ever) {
        return false;
    }
    return (timer_get_time_ns() - last) <= timeout_ns;
}

void TIM22_IRQHandler()
{
    static int c;
    if (__HAL_TIM_GET_FLAG(&htim22, TIM_IT_CC2)) {
        __HAL_TIM_CLEAR_IT(&htim22, TIM_IT_CC2);
        // Captured value
        Timecode_OnInputRisingFallingEdge();
    }
    __HAL_TIM_CLEAR_IT(&htim22, TIM_IT_UPDATE);
}

static void timecode_ctimer_init()
{
    TIM_ClockConfigTypeDef sClockSourceConfig = {0};
    __HAL_RCC_TIM22_CLK_ENABLE();
    htim22.Instance               = TIM22;
    htim22.Init.Prescaler         = 0;
    htim22.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim22.Init.Period            = 0xFFFF;
    htim22.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim22.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim22) != HAL_OK) {
        printf("Unable to initialize timer22\n");
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim22, &sClockSourceConfig) != HAL_OK) {
        printf("Unable to initialize timer2\n");
    }
    //    HAL_NVIC_SetPriority(TIM22_IRQn, 1, 0);
    //    HAL_NVIC_EnableIRQ(TIM22_IRQn);
    HAL_TIM_Base_Start(&htim22);

    TIM_IC_InitTypeDef sConfigIC;
    sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
    sConfigIC.ICPolarity  = TIM_ICPOLARITY_BOTHEDGE;
    sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;    // Every event
    sConfigIC.ICFilter    = 0;

    HAL_StatusTypeDef ret = HAL_TIM_IC_ConfigChannel(&htim22, &sConfigIC, TIM_CHANNEL_2);
    if (ret != HAL_OK) {
        printf("Unable to initialize output compare\n");
    }
    HAL_NVIC_SetPriority(TIM22_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM22_IRQn);
    HAL_TIM_IC_Start_IT(&htim22, TIM_CHANNEL_2);
}

void timecode_init()
{
    timecode_ctimer_init();

    GPIO_InitTypeDef gpioinitstruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();

    gpioinitstruct.Pin       = GPIO_PIN_7;
    gpioinitstruct.Mode      = GPIO_MODE_AF_PP;
    gpioinitstruct.Pull      = GPIO_NOPULL;
    gpioinitstruct.Speed     = GPIO_SPEED_FREQ_MEDIUM;
    gpioinitstruct.Alternate = GPIO_AF0_TIM22;

    HAL_GPIO_Init(GPIOC, &gpioinitstruct);
    HAL_NVIC_SetPriority(EXTI4_15_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(EXTI4_15_IRQn);
}
