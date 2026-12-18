#pragma once

#include <stdbool.h>
#include <stdint.h>

void status_led_init(void);
void status_led_on(void);
void status_led_off(void);

/*
 * Starts a non-blocking blink pattern:
 *   count x (on_ms high, off_ms low), then steady on/off according to end_on.
 */
void status_led_blink_start(uint8_t count, uint16_t on_ms, uint16_t off_ms,
                            bool end_on);

/* Call frequently from the main loop; never blocks. */
void status_led_task(void);
