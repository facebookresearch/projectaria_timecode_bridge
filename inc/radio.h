/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef _RADIO_H_
#define _RADIO_H_

#include <stdint.h>
#include "s2lp.h"

extern uint32_t M2S_GPIO_PIN_IRQ;

int      radio_init(int payload_size);
int      s2lp_transmit(void *payload, uint16_t len);
void     s2lp_irq_handler(void);
uint64_t radio_get_next_tx_time_ns();
void     radio_wait_for_ready(void);
void     radio_clear_ready(void);
int      radio_is_ready(void);
int      radio_set_channel(uint8_t channel);
uint8_t  radio_get_channel(void);
void     radio_set_tx_enabled(int enabled);

/** Drain deferred radio events (e.g. brown-out notice) from thread mode.
 *  Must be called from the main loop, never an ISR. */
void radio_service_events(void);

/* ---- Sniffer / RX mode ---- */
/** Put the radio into continuous receive on the current channel. */
void radio_sniffer_start(void);
/** Stop receiving and restore the broadcast-path IRQ configuration. */
void radio_sniffer_stop(void);
/**
 * Non-blocking fetch of the next received packet. Returns 1 and fills
 * buf/len/rx_time_ns_out when a packet is available (re-arming RX), else 0.
 * `len` is clamped to `bufsize`.
 */
int radio_sniffer_poll(uint8_t *buf, uint8_t bufsize, uint8_t *len, uint64_t *rx_time_ns_out);

#endif
