/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    console_rx.h
 * @brief   Recovery of the console's UART receive path.
 */

#ifndef __TCB_CONSOLE_RX_H
#define __TCB_CONSOLE_RX_H

#ifdef __cplusplus
extern "C" {
#endif

/** Restart console reception if a UART receive error stopped it.
 *  Returns 1 if reception was restarted, 0 if it was still running. */
int console_rx_recover(void);

#ifdef __cplusplus
}
#endif

#endif /* __TCB_CONSOLE_RX_H */
