#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pid.h"
#include "sensor.h"

void ui_init(void);

/* True while an asynchronous OLED frame transfer is in progress. */
bool ui_is_busy(void);

void ui_show_menu(int selection);
void ui_message(const char *msg);
void ui_message_lines(const char *line1, const char *line2);
void ui_show_pid(const pid_t *pid, int mode, int position, int speed);
void ui_show_sensors(const sensor_snapshot_t *snapshot);
