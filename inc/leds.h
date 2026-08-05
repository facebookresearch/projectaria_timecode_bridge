/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file    leds.h
 * @brief   Status LEDs: blue (RX activity), green (TX activity), red (error).
 *
 * Pin assignment:
 *   RED   = PA11  (solid on = error, e.g. no comm with the S2LP radio)
 *   GREEN = PB12  (short flash = a radio message was sent)
 *   BLUE  = PB11  (short flash = a timecode message was received)
 *
 * Flashes are non-blocking: led_*_flash() turns the LED on and arms an
 * expiry; leds_poll() (called from the main loop) turns it back off. The
 * flash arm functions are safe to call from interrupt context.
 */

#ifndef __TCB_LEDS_H
#define __TCB_LEDS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Configure the LED GPIOs and turn all LEDs off. */
void leds_init(void);

/** Start a short blue flash (timecode message received). ISR-safe. */
void led_blue_flash(void);

/** Start a short green flash (radio message sent). ISR-safe. */
void led_green_flash(void);

/** Enable/disable the blue (LTC) and green (TX) flashes. Disabling also turns
 *  the LED off immediately. State is held in RAM; persistence is the caller's
 *  responsibility. */
void led_set_blue_enabled(int en);
void led_set_green_enabled(int en);
int  led_get_blue_enabled(void);
int  led_get_green_enabled(void);

/** Set the solid red error LED on (non-zero) or off (0). ISR-safe. */
void led_error_set(int on);

/** Turn off any flashes whose duration has elapsed. Call from the main loop. */
void leds_poll(void);

#ifdef __cplusplus
}
#endif

#endif /* __TCB_LEDS_H */
