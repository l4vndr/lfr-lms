#include "app.h"

#include <stdio.h>

#include "buttons.h"
#include "buzzer.h"
#include "control.h"
#include "lfr.h"
#include "log.h"
#include "maze_run.h"
#include "ssd1306.h"
#include "status_led.h"
#include "stm32f3xx_hal.h"
#include "ui.h"

static app_state_t state = APP_MENU;
static int menu_selection = 0;
static bool menu_dirty = true;

static void menu_task(void) {
    uint8_t ev = buttons_take_events();

    if (ev & BTN_EVT_BTN1_PRESS) {
        menu_selection = (menu_selection + 1) % 2;
        beep();
        menu_dirty = true;
    }

    if (ev & BTN_EVT_BTN2_PRESS) {
        beep();
        if (menu_selection == 0) {
            lfr_init();
            state = APP_LFR;
        } else {
            maze_run_init();
            state = APP_LMS;
        }
        return;
    }

    if (menu_dirty && !ui_is_busy()) {
        ui_show_menu(menu_selection);
        menu_dirty = false;
    }
}

void app_init(void) {
    log_init();
    printf("\nC-BOT STM32F303K8 firmware boot\n");

    control_init();
    buzzer_init();
    status_led_init();
    ui_init();

    state = APP_MENU;
    menu_selection = 0;
    menu_dirty = true;
}

void app_run(void) {
    /*
     * Low-priority cooperative tasks. The 1 kHz control loop lives in
     * SysTick_Handler at the highest interrupt priority and never depends on
     * how long these tasks take.
     */
    ssd1306_Task();
    log_task();
    buzzer_task();
    status_led_task();

    switch (state) {
    case APP_MENU:
        menu_task();
        break;

    case APP_LFR:
        if (lfr_task()) {
            control_stop();
            status_led_off();
            state = APP_MENU;
            menu_dirty = true;
        }
        break;

    case APP_LMS:
        if (maze_run_task()) {
            control_stop();
            status_led_off();
            state = APP_MENU;
            menu_dirty = true;
        }
        break;
    }
}
