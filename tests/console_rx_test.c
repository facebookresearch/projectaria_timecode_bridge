/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/* Build and run from the project root:
 *   cc -std=gnu11 -Wall -Itests/stubs tests/console_rx_test.c -o /tmp/console_rx_test &&
 * /tmp/console_rx_test
 */

#include "stm32l0xx_hal.h"
#include "Platform_Configuration_CLI.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

USART_TypeDef test_usart1;
USART_TypeDef test_usart2 = {.ISR = USART_ISR_TXE};

/* The SDK's RX ring (SDK_EVAL_COM_DMA.c): the DMA writes rxQ circularly from
 * rxQ[0], and the reader consumes it from rxTail. */
uint8_t  rxQ[NUCLEO_UARTx_RX_QUEUE_SIZE];
uint16_t rxTail;

static UART_HandleTypeDef console_uart = {.Instance = USART2};
static UART_HandleTypeDef other_uart   = {.Instance = USART1};

static int      dma_running;
static uint16_t dma_head;
static int      receive_dma_busy_count;

#include "../src/syscalls_meta.c"

HAL_StatusTypeDef HAL_UART_Receive_DMA(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size)
{
    assert(huart == &console_uart);
    assert(pData == rxQ && Size == sizeof(rxQ));
    if (receive_dma_busy_count > 0) {
        receive_dma_busy_count--;
        return HAL_BUSY;
    }
    if (dma_running) {
        return HAL_ERROR; /* HAL_DMA_Start_IT refuses a channel that is still busy. */
    }
    dma_running = 1;
    dma_head    = 0;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart)
{
    assert(huart == &console_uart);
    dma_running = 0;
    return HAL_OK;
}

/* Mirrors the SDK's Read_Buffer_Pop: the DMA's write position bounds the read. */
uint8_t __io_getcharNonBlocking_sdk(uint8_t *data)
{
    if (rxTail == dma_head) {
        return 0;
    }
    *data  = rxQ[rxTail];
    rxTail = (uint16_t)((rxTail + 1u) % sizeof(rxQ));
    return 1;
}

static void host_sends(const char *s)
{
    for (; *s != '\0' && dma_running; s++) {
        rxQ[dma_head] = (uint8_t)*s;
        dma_head      = (uint16_t)((dma_head + 1u) % sizeof(rxQ));
    }
}

static const char *cli_reads(void)
{
    static char out[sizeof(rxQ) + 1];
    size_t      n = 0;
    uint8_t     c;

    while (n < sizeof(out) - 1 && __io_getcharNonBlocking(&c)) {
        out[n++] = (char)c;
    }
    out[n] = '\0';
    return out;
}

/* What HAL_UART_IRQHandler does on a framing, noise or overrun error while the
 * RX DMA runs: it aborts the DMA, then calls the error callback. */
static void line_error(void)
{
    dma_running = 0;
    HAL_UART_ErrorCallback(&console_uart);
}

static void boot_console(void)
{
    memset(rxQ, 0, sizeof(rxQ));
    rxTail                 = 0;
    dma_running            = 0;
    receive_dma_busy_count = 0;
    assert(HAL_UART_Receive_DMA(&console_uart, rxQ, sizeof(rxQ)) == HAL_OK);
}

static void input_after_a_line_error_reaches_the_cli(void)
{
    boot_console();
    host_sends("chan 12\r");
    line_error();
    host_sends("show\r");
    assert(strcmp(cli_reads(), "chan 12\r") == 0);

    host_sends("sniff off\r");
    assert(strcmp(cli_reads(), "sniff off\r") == 0);
}

static void error_on_another_uart_leaves_the_console_running(void)
{
    boot_console();
    host_sends("chan ");
    HAL_UART_ErrorCallback(&other_uart);
    host_sends("12\r");
    assert(strcmp(cli_reads(), "chan 12\r") == 0);
}

static void failed_restart_is_retried_without_replaying_old_input(void)
{
    boot_console();
    host_sends("chan 12\r");
    assert(strcmp(cli_reads(), "chan 12\r") == 0);
    line_error();
    receive_dma_busy_count = 1;
    assert(strcmp(cli_reads(), "") == 0);
    assert(!dma_running);

    assert(strcmp(cli_reads(), "") == 0);
    host_sends("show\r");
    assert(strcmp(cli_reads(), "show\r") == 0);
}

/* An overrun the HAL sees before the DMA request is enabled reports the error
 * without aborting the DMA channel it just started. */
static void restart_stops_a_dma_channel_left_running(void)
{
    boot_console();
    host_sends("bid 7");
    HAL_UART_ErrorCallback(&console_uart);
    assert(strcmp(cli_reads(), "bid 7") == 0);
    assert(dma_running && dma_head == 0); /* a fresh transfer, not the old one */

    host_sends("\r");
    assert(strcmp(cli_reads(), "\r") == 0);
}

int main(void)
{
    input_after_a_line_error_reaches_the_cli();
    error_on_another_uart_leaves_the_console_running();
    failed_restart_is_retried_without_replaying_old_input();
    restart_stops_a_dma_channel_left_running();
    puts("console_rx_test: PASS");
    return 0;
}
