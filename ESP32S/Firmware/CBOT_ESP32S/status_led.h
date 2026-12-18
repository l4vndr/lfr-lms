#pragma once

#include <Arduino.h>
#include "config.h"

/* Non-blocking status LED on/off and blink patterns. */
void statusLedInit(void);
void statusLedOn(void);
void statusLedOff(void);
void statusLedBlinkStart(uint8_t count, uint16_t onMs, uint16_t offMs,
                         bool endOn);
void statusLedTask(void);
