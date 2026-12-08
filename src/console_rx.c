/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    console_rx.c
 * @brief   Restarts console reception after a UART receive error.
 *
 * The console receives through a circular DMA into the SDK's rxQ ring
 * (SDK_EVAL_COM_DMA.c). In DMA mode the HAL treats any receive error (framing,
 * noise or overrun) as blocking: its IRQ handler clears CR3.DMAR, aborts the RX
 * DMA and calls HAL_UART_ErrorCallback, and nothing starts reception again. The
 * console then ignores all input until the next reset, while output keeps
 * working.
 */

#include "console_rx.h"

#include "Platform_Configuration_CLI.h"
#include "cube_hal.h"
#include "stm32l0xx_nucleo.h" /* huart2 macro alias for hcom_uart[COM1] */

#include <stdint.h>

/* RX ring owned by SDK_EVAL_COM_DMA.c */
extern uint8_t           rxQ[];
extern uint16_t          rxHead;
extern uint16_t          rxTail;
extern volatile uint16_t rxUsed;

int console_rx_recover(void)
{
    if ((huart2.Instance->CR3 & USART_CR3_DMAR) != 0U) {
        return 0;
    }
    /* The error abort finishes in the DMA abort callback. */
    if (huart2.RxState != HAL_UART_STATE_READY) {
        return 0;
    }

    __HAL_UART_CLEAR_FLAG(
        &huart2, UART_CLEAR_PEF | UART_CLEAR_FEF | UART_CLEAR_NEF | UART_CLEAR_OREF);
    __HAL_UART_SEND_REQ(&huart2, UART_RXDATA_FLUSH_REQUEST);

    if (HAL_UART_Receive_DMA(&huart2, rxQ, NUCLEO_UARTx_RX_QUEUE_SIZE) != HAL_OK) {
        return 0;
    }
    /* The restarted DMA writes from the start of the ring again. */
    rxHead = 0;
    rxTail = 0;
    rxUsed = 0;
    return 1;
}
