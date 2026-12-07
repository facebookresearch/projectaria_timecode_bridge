/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef TCB_TEST_STM32L0XX_HAL_H
#define TCB_TEST_STM32L0XX_HAL_H

#include <stdint.h>

typedef struct {
    volatile uint32_t ISR;
    volatile uint32_t TDR;
} USART_TypeDef;

extern USART_TypeDef test_usart1;
extern USART_TypeDef test_usart2;

#define USART1        (&test_usart1)
#define USART2        (&test_usart2)
#define USART_ISR_TXE (1UL << 7)

typedef enum {
    HAL_OK = 0,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT,
} HAL_StatusTypeDef;

typedef struct {
    USART_TypeDef *Instance;
} UART_HandleTypeDef;

HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);

#endif /* TCB_TEST_STM32L0XX_HAL_H */
