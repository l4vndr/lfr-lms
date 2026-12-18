#pragma once

#include <Arduino.h>
#include "pid.h"

/* OLED screen helpers shared by the menu, LFR, and LMS modes. */
bool uiIsBusy(void);
bool uiMessageLines(const char *line1, const char *line2);
bool uiShowMenu(int selection);
bool uiShowPid(const PidConfig *cfg, int mode, int position, int speed,
               float yawDps, bool gyroOk);
