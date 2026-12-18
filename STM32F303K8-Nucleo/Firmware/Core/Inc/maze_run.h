#pragma once

#include <stdbool.h>

void maze_run_init(void);

/*
 * Non-blocking LMS task. Call from the main loop as fast as possible.
 * Returns true when the user chooses to leave LMS and return to the menu.
 */
bool maze_run_task(void);
