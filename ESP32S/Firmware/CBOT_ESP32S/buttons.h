#pragma once

#include <Arduino.h>
#include "config.h"

typedef struct {
    bool raw;
    bool stable;
    uint16_t debounceMs;
    uint32_t heldMs;
    bool repeatStarted;
} button_state_t;

/* Debounced buttons, sampled from the 1 kHz control task. */
void buttonsInit(void);
void buttonsTick(void);
bool buttonsBtn1Down(void);
bool buttonsBtn2Down(void);
uint8_t buttonsTakeEvents(void);
