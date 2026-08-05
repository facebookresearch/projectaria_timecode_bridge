/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    stm32l0xx_it.c
 * @brief   Interrupt service routines for STM32L053R8 (Cortex-M0+).
 */

#include "stm32l0xx_it.h"
#include "cube_hal.h"
#include "stm32l0xx_nucleo.h" /* huart2 macro alias for hcom_uart[COM1] */

extern DMA_HandleTypeDef hdma_usart2_rx;
extern DMA_HandleTypeDef hdma_usart2_tx;

/******************************************************************************/
/*            Cortex-M0+ Processor Exceptions Handlers                        */
/******************************************************************************/

void NMI_Handler(void) {}

void HardFault_Handler(void)
{
    while (1) {
    }
}

void SVC_Handler(void) {}

void PendSV_Handler(void) {}

/* SysTick_Handler is application-owned: the startup vector is a weak
 * Default_Handler (infinite loop). Without this strong override HAL_Delay()
 * and HAL_GetTick() would hang because uwTick is never incremented. */
void SysTick_Handler(void)
{
    HAL_IncTick();
}

/******************************************************************************/
/*                 STM32L0xx Peripheral Interrupt Handlers                    */
/******************************************************************************/

void EXTI0_1_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_0) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0);
    }

    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_1) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_1);
    }
}

void EXTI2_3_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_2) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_2);
    }

    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_3) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_3);
    }
}

void EXTI4_15_IRQHandler(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_4) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_4);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_5) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_5);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_6) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_6);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_7) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_7);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_8) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_8);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_9) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_9);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_10) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_10);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_11) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_11);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_12) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_12);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_13) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_13);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_14) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_14);
    }
    else if (__HAL_GPIO_EXTI_GET_IT(GPIO_PIN_15) != RESET) {
        HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_15);
    }
}

/* USART2 RX/TX DMA. Without this, the HAL transfer-complete callback never
 * fires and CLI output stalls after the first DMA chunk. */
void DMA1_Channel4_5_6_7_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart2_tx);
    HAL_DMA_IRQHandler(&hdma_usart2_rx);
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart2);
}
