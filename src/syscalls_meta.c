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
 *          through the SDK's shared HAL/DMA TX paths.
 */

#include <stm32l0xx.h>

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
