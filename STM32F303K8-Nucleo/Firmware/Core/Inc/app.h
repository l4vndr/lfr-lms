#pragma once

typedef enum {
    APP_MENU,
    APP_LFR,
    APP_LMS
} app_state_t;

void app_init(void);
void app_run(void);
