#pragma once

#include <Arduino.h>

/* LFR mode: calibrate, start, and live PID/speed tuning with the buttons. */
void lfrInit(void);
bool lfrTask(void);
