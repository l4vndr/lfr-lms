#pragma once

#include <Arduino.h>

typedef enum {
    APP_MENU = 0,
    APP_LFR,
    APP_LMS
} app_state_t;

/* Top-level UI task: menu + LFR/LMS mode dispatch, OLED, LED, buzzer. */
void appInit(void);
void uiTask(void *arg);
int appGetState(void);
