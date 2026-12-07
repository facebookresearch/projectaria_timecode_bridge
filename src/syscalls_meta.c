/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    syscalls_meta.c
 * @brief   Console-reliability overrides layered on top of the STM32CubeIDE
 *          syscalls.c pulled from the vendor SDK. Provides a bare-register
 *          blocking __io_putchar and a strong _write so printf never routes
 *          through the SDK's shared HAL/DMA TX paths, and restarts console
 *          reception after a UART error.
 */

#include <stm32l0xx_hal.h>
#include <Platform_Configuration_CLI.h>

/* The SDK's RX DMA ring and its read index (SDK_EVAL_COM_DMA.c). */
extern uint8_t  rxQ[NUCLEO_UARTx_RX_QUEUE_SIZE];
extern uint16_t rxTail;

/* SDK_EVAL_COM_DMA.c's reader, renamed in CMakeLists.txt so the one below wraps it. */
uint8_t __io_getcharNonBlocking_sdk(uint8_t *data);

static UART_HandleTypeDef *volatile stopped_console_rx;

/* Bare-register blocking console output on USART2 (ST-LINK VCOM). Bypasses the
 * HAL/DMA TX path entirely -- no shared-handle state, no timeout, no dropped
 * bytes -- so printf (via _write) and the CLI echo transmit reliably even under
 * burst. RX still uses the HAL DMA path on the other handle (RDR is
 * independent of TDR). The USART is already enabled/baud-configured by
 * BSP_COM_Init + SdkEvalComBaudrate before any output. */
int __io_putchar(int ch)
{
    while ((USART2->ISR & USART_ISR_TXE) == 0U) {
    }
    USART2->TDR = (uint32_t)((uint8_t)ch);
    return ch;
}

/* Strong (non-weak) so this blocking implementation is the sole _write and
 * printf output goes through __io_putchar (blocking UART), not the SDK's racy
 * DMA TX queue -- see the _write rename in CMakeLists.txt. Overrides the weak
 * _write shipped by vendor syscalls.c. */
int _write(int file, char *ptr, int len)
{
    (void)file;
    int DataIdx;

    for (DataIdx = 0; DataIdx < len; DataIdx++) {
        __io_putchar(*ptr++);
    }
    return len;
}

/* Overrides the HAL's empty weak hook. On any receive error the HAL aborts the
 * console's RX DMA and leaves restarting it to the application.
 * The restart resets rxTail, which the SDK reader updates with interrupts
 * enabled, so it waits for the next read instead of running here. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        stopped_console_rx = huart;
    }
}

static void restart_stopped_console_rx(void)
{
    UART_HandleTypeDef *huart = stopped_console_rx;

    if (huart == NULL) {
        return;
    }
    stopped_console_rx = NULL;

    /* The error can leave the DMA running, or error flags and a stale byte in
     * the receiver. */
    (void)HAL_UART_AbortReceive(huart);
    if (HAL_UART_Receive_DMA(huart, rxQ, NUCLEO_UARTx_RX_QUEUE_SIZE) != HAL_OK) {
        stopped_console_rx = huart;
        return;
    }
    /* Only after a successful restart: the DMA now writes from rxQ[0]. */
    rxTail = 0;
}

/* The console's only reader, so the restart never interleaves with the SDK
 * reader's update of rxTail. It restarts only once the ring is drained, so
 * input received before the error still reaches the CLI. */
uint8_t __io_getcharNonBlocking(uint8_t *data)
{
    if (__io_getcharNonBlocking_sdk(data)) {
        return 1;
    }
    restart_stopped_console_rx();
    return 0;
}
