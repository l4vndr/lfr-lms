#pragma once

#include <stdbool.h>

void lfr_init(void);

/*
 * Non-blocking LFR task. Call from the main loop as fast as possible.
 * Returns true when the user holds both buttons to return to the menu.
 */
bool lfr_task(void);
