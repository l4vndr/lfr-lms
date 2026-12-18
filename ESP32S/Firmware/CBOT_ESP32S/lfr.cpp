#include "lfr.h"

#include "buttons.h"
#include "config.h"
#include "control.h"
#include "log.h"
#include "sensor.h"
#include "status_led.h"
#include "ui.h"
#include "util.h"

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

#define LFR_EXIT_HOLD_MS   1200U
#define LFR_REFRESH_MS     150U



static lfr_state_t g_lfrState = LFR_WAIT_CALIBRATE;
static edit_mode_t g_editMode = EDIT_KP;
static bool g_chordLatched = false;
static bool g_exitHoldActive = false;
static uint32_t g_exitHoldStart = 0;
static uint32_t g_lastDisplayMs = 0;
static bool g_lfrScreenDirty = true;

static bool refreshDashboard(void) {
    if (uiIsBusy()) return false;

    sensor_snapshot_t snap;
    PidConfig cfg;
    int baseSpeed = 0;
    ControlTelemetry telem;
    sensorGetSnapshot(&snap);
    controlLfrGetConfig(&cfg, &baseSpeed);
    controlGetTelemetry(&telem);

    if (uiShowPid(&cfg, (int)g_editMode, snap.position, baseSpeed,
                  telem.yawRateDps, telem.gyroOk)) {
        g_lastDisplayMs = millis();
        return true;
    }
    return false;
}

static void lfrRefreshScreen(void) {
    if (!g_lfrScreenDirty || uiIsBusy()) return;

    bool started = false;
    switch (g_lfrState) {
        case LFR_WAIT_CALIBRATE:
            started = uiMessageLines("LFR MODE", "BTN1: Calibrate");
            break;
        case LFR_CALIBRATING:
            started = uiMessageLines("Calibrating...", "Keep on track");
            break;
        case LFR_WAIT_START:
            started = uiMessageLines("BTN2: Start", "BTN1: Recal");
            break;
        case LFR_RUNNING:
            if (refreshDashboard()) g_lfrScreenDirty = false;
            return;
    }
    if (started) g_lfrScreenDirty = false;
}

static void lfrApplyTuning(int direction) {
    PidConfig cfg;
    int baseSpeed = 0;
    controlLfrGetConfig(&cfg, &baseSpeed);

    switch (g_editMode) {
        case EDIT_KP:
            cfg.kp = clampFloat(cfg.kp + 0.005f * (float)direction, 0.0f, 5.0f);
            break;
        case EDIT_KD:
            cfg.kd = clampFloat(cfg.kd + 0.05f * (float)direction, 0.0f, 50.0f);
            break;
        case EDIT_SPEED:
            baseSpeed += 10 * direction;
            baseSpeed = clampInt(baseSpeed, 0, 255);
            break;
        default:
            return;
    }

    controlLfrSetGains(cfg.kp, cfg.ki, cfg.kd);
    controlLfrSetBaseSpeed(baseSpeed);
    refreshDashboard();
}

void lfrInit(void) {
    controlStop();
    g_lfrState = LFR_WAIT_CALIBRATE;
    g_editMode = EDIT_KP;
    g_chordLatched = false;
    g_exitHoldActive = false;
    g_lastDisplayMs = 0;
    g_lfrScreenDirty = true;
    statusLedOff();
    logPrintf("\nLFR MODE\n");
}

bool lfrTask(void) {
    uint8_t ev = buttonsTakeEvents();
    uint32_t now = millis();

    bool b1 = buttonsBtn1Down();
    bool b2 = buttonsBtn2Down();
    bool both = b1 && b2;

    if (both) {
        if (!g_exitHoldActive) {
            g_exitHoldActive = true;
            g_exitHoldStart = now;
        } else if ((uint32_t)(now - g_exitHoldStart) >= LFR_EXIT_HOLD_MS) {
            controlStop();
            logPrintf("LFR RETURN TO MENU\n");
            return true;
        }
    } else {
        g_exitHoldActive = false;
    }

    switch (g_lfrState) {
        case LFR_WAIT_CALIBRATE:
            if (ev & BTN_EVT_BTN1_PRESS) {
                controlStartCalibration();
                g_lfrState = LFR_CALIBRATING;
                g_lfrScreenDirty = true;
            }
            break;

        case LFR_CALIBRATING:
            if (controlCalibrationDone()) {
                sensorLogCalibration();
                g_lfrState = LFR_WAIT_START;
                g_lfrScreenDirty = true;
            }
            break;

        case LFR_WAIT_START:
            if (ev & BTN_EVT_BTN1_PRESS) {
                controlStartCalibration();
                g_lfrState = LFR_CALIBRATING;
                g_lfrScreenDirty = true;
            } else if (ev & BTN_EVT_BTN2_PRESS) {
                g_editMode = EDIT_KP;
                g_chordLatched = false;
                controlLfrStartConfigured();
                refreshDashboard();
                g_lfrState = LFR_RUNNING;
                g_lfrScreenDirty = true;
            }
            break;

        case LFR_RUNNING:
            if (both) {
                if (!g_chordLatched) {
                    g_chordLatched = true;
                    g_editMode =
                        (edit_mode_t)((g_editMode + 1) % EDIT_MODE_COUNT);
                    refreshDashboard();
                }
            } else {
                g_chordLatched = false;
                if (ev & (BTN_EVT_BTN1_PRESS | BTN_EVT_BTN1_REPEAT)) {
                    lfrApplyTuning(+1);
                }
                if (ev & (BTN_EVT_BTN2_PRESS | BTN_EVT_BTN2_REPEAT)) {
                    lfrApplyTuning(-1);
                }
            }

            if ((uint32_t)(now - g_lastDisplayMs) >= LFR_REFRESH_MS) {
                if (refreshDashboard()) g_lfrScreenDirty = false;
            }
            break;
    }

    lfrRefreshScreen();
    return false;
}
