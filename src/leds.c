/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    leds.c
 * @brief   Status LEDs: blue (RX activity), green (TX activity), red (error).
 */

#include "leds.h"
#include "timer.h"
#include <cube_hal.h>

/* Pin assignment (active high: drive high to light the LED). */
#define LED_RED_PORT   GPIOA
#define LED_RED_PIN    GPIO_PIN_11
#define LED_GREEN_PORT GPIOB
#define LED_GREEN_PIN  GPIO_PIN_12
#define LED_BLUE_PORT  GPIOB
#define LED_BLUE_PIN   GPIO_PIN_11

/* Flash on-time in milliseconds. */
#define LED_FLASH_MS 25u

static volatile uint32_t s_blue_off_ms   = 0;
static volatile uint32_t s_green_off_ms  = 0;
static volatile uint8_t  s_blue_on       = 0;
static volatile uint8_t  s_green_on      = 0;
static volatile uint8_t  s_blue_enabled  = 1; /* LTC LED on by default */
static volatile uint8_t  s_green_enabled = 0; /* TX LED off by default */

static uint32_t now_ms(void)
{
    return (uint32_t)(timer_get_time_ns() / 1000000ull);
}

void leds_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Start with everything off. */
    HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_BLUE_PORT, LED_BLUE_PIN, GPIO_PIN_RESET);

    GPIO_InitTypeDef gpio = {0};
    gpio.Mode             = GPIO_MODE_OUTPUT_PP;
    gpio.Pull             = GPIO_NOPULL;
    gpio.Speed            = GPIO_SPEED_FREQ_LOW;

    gpio.Pin = LED_RED_PIN;
    HAL_GPIO_Init(LED_RED_PORT, &gpio); /* PA11 */

    gpio.Pin = LED_GREEN_PIN | LED_BLUE_PIN;
    HAL_GPIO_Init(LED_GREEN_PORT, &gpio); /* PB11 + PB12 */
}

void led_blue_flash(void)
{
    if (!s_blue_enabled) {
        return;
    }
    HAL_GPIO_WritePin(LED_BLUE_PORT, LED_BLUE_PIN, GPIO_PIN_SET);
    s_blue_off_ms = now_ms() + LED_FLASH_MS; /* atomic 32-bit store */
    s_blue_on     = 1;
}

void led_green_flash(void)
{
    if (!s_green_enabled) {
        return;
    }
    HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_SET);
    s_green_off_ms = now_ms() + LED_FLASH_MS;
    s_green_on     = 1;
}

void led_set_blue_enabled(int en)
{
    /* Mask interrupts so the disable is observed atomically by led_blue_flash()
     * (ISR context) and can't leave the LED stuck on. */
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    s_blue_enabled = en;
    if (!s_blue_enabled) {
        HAL_GPIO_WritePin(LED_BLUE_PORT, LED_BLUE_PIN, GPIO_PIN_RESET);
        s_blue_on = 0;
    }
    __set_PRIMASK(primask);
}

void led_set_green_enabled(int en)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    s_green_enabled = en;
    if (!s_green_enabled) {
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_RESET);
        s_green_on = 0;
    }
    __set_PRIMASK(primask);
}

int led_get_blue_enabled(void)
{
    return s_blue_enabled;
}

int led_get_green_enabled(void)
{
    return s_green_enabled;
}

void led_error_set(int on)
{
    HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void leds_poll(void)
{
    uint32_t now = now_ms();

    /* The expiry check + GPIO-off + flag-clear is a read-modify-write on flags
     * shared with the ISR-context flash arm functions; mask interrupts so a
     * flash that fires mid-sequence can't be clobbered (LED stuck on). */
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (s_blue_on && (int32_t)(now - s_blue_off_ms) >= 0) {
        HAL_GPIO_WritePin(LED_BLUE_PORT, LED_BLUE_PIN, GPIO_PIN_RESET);
        s_blue_on = 0;
    }
    __set_PRIMASK(primask);

    primask = __get_PRIMASK();
    __disable_irq();
    if (s_green_on && (int32_t)(now - s_green_off_ms) >= 0) {
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_RESET);
        s_green_on = 0;
    }
    __set_PRIMASK(primask);
}
