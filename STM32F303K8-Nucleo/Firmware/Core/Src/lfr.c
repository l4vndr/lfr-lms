#include "lfr.h"

#include <stdio.h>

#include "buttons.h"
#include "control.h"
#include "pid.h"
#include "sensor.h"
#include "stm32f3xx_hal.h"
#include "ui.h"

/*
 * Non-blocking LFR state machine.
 *
 * Sensor calibration and PID steering are handled by the 1 ms control tick in
 * control.c; this task only handles menu prompts, live tuning, and the OLED
 * dashboard. No HAL_Delay() is used during runtime.
 */

#define LFR_EXIT_HOLD_MS   1200U
#define LFR_REFRESH_MS     150U

typedef enum {
    EDIT_KP = 0,
    EDIT_KD,
    EDIT_SPEED,
    EDIT_MODE_COUNT
} edit_mode_t;

typedef enum {
    LFR_WAIT_CALIBRATE = 0,
    LFR_CALIBRATING,
    LFR_WAIT_START,
    LFR_RUNNING
} lfr_state_t;

static lfr_state_t state = LFR_WAIT_CALIBRATE;
static edit_mode_t edit_mode = EDIT_KP;
static bool chord_latched = false;
static bool exit_hold_active = false;
static uint32_t exit_hold_start = 0;
static uint32_t last_display_ms = 0;
static bool screen_dirty = true;

static float clampf(float v, float lo, float hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static void refresh_dashboard(void) {
    if (ui_is_busy()) {
        return;
    }

    sensor_snapshot_t snap;
    pid_t pid;
    int base_speed = 0;

    sensor_get_snapshot(&snap);
    control_lfr_get_config(&pid, &base_speed);
    ui_show_pid(&pid, (int)edit_mode, snap.position, base_speed);

    last_display_ms = HAL_GetTick();
    screen_dirty = false;
}

static void refresh_screen(void) {
    if (!screen_dirty || ui_is_busy()) {
        return;
    }

    switch (state) {
    case LFR_WAIT_CALIBRATE:
        ui_message_lines("LFR MODE", "BTN1: Calibrate");
        break;
    case LFR_CALIBRATING:
        ui_message_lines("Calibrating...", "Keep on track");
        break;
    case LFR_WAIT_START:
        ui_message_lines("BTN2: Start", "BTN1: Recal");
        break;
    case LFR_RUNNING:
        refresh_dashboard();
        return;
    }

    screen_dirty = false;
}

static void apply_tuning(int direction) {
    pid_t pid;
    int base_speed = 0;

    control_lfr_get_config(&pid, &base_speed);

    switch (edit_mode) {
    case EDIT_KP:
        pid.kp = clampf(pid.kp + 0.005f * (float)direction, 0.0f, 5.0f);
        break;
    case EDIT_KD:
        pid.kd = clampf(pid.kd + 0.05f * (float)direction, 0.0f, 50.0f);
        break;
    case EDIT_SPEED:
        base_speed += 10 * direction;
        if (base_speed < 0) {
            base_speed = 0;
        } else if (base_speed > 255) {
            base_speed = 255;
        }
        break;
    default:
        return;
    }

    control_lfr_set_gains(pid.kp, pid.ki, pid.kd);
    control_lfr_set_base_speed(base_speed);
    refresh_dashboard();
}

void lfr_init(void) {
    control_stop();
    state = LFR_WAIT_CALIBRATE;
    edit_mode = EDIT_KP;
    chord_latched = false;
    exit_hold_active = false;
    last_display_ms = 0;
    screen_dirty = true;
}

bool lfr_task(void) {
    uint8_t ev = buttons_take_events();
    uint32_t now = HAL_GetTick();

    bool b1 = buttons_btn1_down();
    bool b2 = buttons_btn2_down();
    bool both = b1 && b2;

    /* Holding both buttons for 1.2 s leaves LFR and returns to the menu. */
    if (both) {
        if (!exit_hold_active) {
            exit_hold_active = true;
            exit_hold_start = now;
        } else if ((uint32_t)(now - exit_hold_start) >= LFR_EXIT_HOLD_MS) {
            control_stop();
            printf("LFR RETURN TO MENU\n");
            return true;
        }
    } else {
        exit_hold_active = false;
    }

    switch (state) {
    case LFR_WAIT_CALIBRATE:
        if (ev & BTN_EVT_BTN1_PRESS) {
            control_start_calibration();
            state = LFR_CALIBRATING;
            screen_dirty = true;
        }
        break;

    case LFR_CALIBRATING:
        if (control_calibration_done()) {
            sensor_log_calibration();
            state = LFR_WAIT_START;
            screen_dirty = true;
        }
        break;

    case LFR_WAIT_START:
        if (ev & BTN_EVT_BTN1_PRESS) {
            control_start_calibration();
            state = LFR_CALIBRATING;
            screen_dirty = true;
        } else if (ev & BTN_EVT_BTN2_PRESS) {
            edit_mode = EDIT_KP;
            chord_latched = false;
            control_lfr_start(LFR_KP_DEFAULT, LFR_KI_DEFAULT, LFR_KD_DEFAULT,
                              LFR_SPEED_DEFAULT);
            refresh_dashboard();
            state = LFR_RUNNING;
            screen_dirty = true;
        }
        break;

    case LFR_RUNNING:
        if (both) {
            /* Both pressed: cycle EDIT_KP -> EDIT_KD -> EDIT_SPEED once. */
            if (!chord_latched) {
                chord_latched = true;
                edit_mode = (edit_mode_t)((edit_mode + 1) % EDIT_MODE_COUNT);
                refresh_dashboard();
            }
        } else {
            chord_latched = false;

            if (ev & (BTN_EVT_BTN1_PRESS | BTN_EVT_BTN1_REPEAT)) {
                apply_tuning(+1);
            }
            if (ev & (BTN_EVT_BTN2_PRESS | BTN_EVT_BTN2_REPEAT)) {
                apply_tuning(-1);
            }
        }

        if ((uint32_t)(now - last_display_ms) >= LFR_REFRESH_MS) {
            refresh_dashboard();
        }
        break;
    }

    refresh_screen();
    return false;
}
