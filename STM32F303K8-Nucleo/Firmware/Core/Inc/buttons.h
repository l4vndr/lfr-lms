#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "stm32f3xx_hal.h"

#define BTN_EVT_BTN1_PRESS   0x01U
#define BTN_EVT_BTN1_RELEASE 0x02U
#define BTN_EVT_BTN2_PRESS   0x04U
#define BTN_EVT_BTN2_RELEASE 0x08U
#define BTN_EVT_BTN1_REPEAT  0x10U
#define BTN_EVT_BTN2_REPEAT  0x20U

#define BTN_DEBOUNCE_MS      20U
#define BTN_REPEAT_DELAY_MS  400U
#define BTN_REPEAT_RATE_MS   100U

void buttons_init(void);
void buttons_tick(void);
bool buttons_btn1_down(void);
bool buttons_btn2_down(void);

/* Returns and clears latched press/release/repeat events. */
uint8_t buttons_take_events(void);
