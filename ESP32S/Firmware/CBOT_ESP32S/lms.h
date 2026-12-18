#pragma once

#include <Arduino.h>

/* LMS maze solver mode (explore, optimise route, solve shortest path). */
void lmsInit(void);
bool lmsTask(void);
int lmsGetState(void);
