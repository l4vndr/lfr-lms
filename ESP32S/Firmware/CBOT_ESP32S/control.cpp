#include "control.h"

#include "buttons.h"
#include "gyro.h"
#include "motors.h"
#include "sync.h"
#include "util.h"

static SharedControl g_ctrl;
static ControlTelemetry g_telem;

static int g_appliedLeft = 0;
static int g_appliedRight = 0;

static GyroPidState g_lfrPid;
static GyroPidState g_mazePid;
static uint32_t g_lastLfrResetSeq = 0;
static uint32_t g_lastMazeResetSeq = 0;
static int g_mazeSpeed = MAZE_START_SPEED;
static uint32_t g_mazeRampTicks = 0;

static const int g_mazeWeights[SENSOR_COUNT] = {
    7, 6, 5, 4, 3, 2, 1, 0, 0, -1, -2, -3, -4, -5, -6, -7
};

static void applyMotors(int left, int right) {
    left = clampInt(left, -255, 255);
    right = clampInt(right, -255, 255);
    if (left != g_appliedLeft) {
        motorLeft(left);
        g_appliedLeft = left;
    }
    if (right != g_appliedRight) {
        motorRight(right);
        g_appliedRight = right;
    }
}

void controlInit(void) {
    sensorInit();
    buttonsInit();

    memset(&g_ctrl, 0, sizeof(g_ctrl));
    g_ctrl.mode = CTRL_IDLE;
    g_ctrl.lfrCfg.kp = LFR_KP_DEFAULT;
    g_ctrl.lfrCfg.ki = LFR_KI_DEFAULT;
    g_ctrl.lfrCfg.kd = LFR_KD_DEFAULT;
    g_ctrl.lfrCfg.gyroBlend = GYRO_BLEND_DEFAULT;
    g_ctrl.lfrCfg.gyroScale = GYRO_SCALE_DEFAULT;
    g_ctrl.lfrSpeed = LFR_SPEED_DEFAULT;
    g_ctrl.mazeCfg.kp = MAZE_KP_DEFAULT;
    g_ctrl.mazeCfg.ki = MAZE_KI_DEFAULT;
    g_ctrl.mazeCfg.kd = MAZE_KD_DEFAULT;
    g_ctrl.mazeCfg.gyroBlend = GYRO_BLEND_DEFAULT;
    g_ctrl.mazeCfg.gyroScale = GYRO_SCALE_DEFAULT;
    g_ctrl.mazeStartSpeed = MAZE_START_SPEED;
    g_ctrl.mazeTargetSpeed = MAZE_LINE_SPEED;

    memset(&g_telem, 0, sizeof(g_telem));
    g_appliedLeft = 0;
    g_appliedRight = 0;
    gyroPidReset(&g_lfrPid);
    gyroPidReset(&g_mazePid);
    g_lastLfrResetSeq = 0;
    g_lastMazeResetSeq = 0;
    g_mazeSpeed = MAZE_START_SPEED;
    g_mazeRampTicks = 0;
}

void controlStartCalibration(void) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.calibrationDone = false;
    g_ctrl.calibrationRequest = true;
    g_ctrl.mode = CTRL_CALIBRATING;
    portEXIT_CRITICAL(&g_stateMux);
}

bool controlIsCalibrating(void) {
    portENTER_CRITICAL(&g_stateMux);
    bool v = (g_ctrl.mode == CTRL_CALIBRATING);
    portEXIT_CRITICAL(&g_stateMux);
    return v;
}

bool controlCalibrationDone(void) {
    portENTER_CRITICAL(&g_stateMux);
    bool v = g_ctrl.calibrationDone;
    portEXIT_CRITICAL(&g_stateMux);
    return v;
}

void controlStop(void) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.openLeft = 0;
    g_ctrl.openRight = 0;
    g_ctrl.mode = CTRL_IDLE;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlSetOpenLoop(int left, int right) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.openLeft = left;
    g_ctrl.openRight = right;
    g_ctrl.mode = CTRL_OPEN_LOOP;
    portEXIT_CRITICAL(&g_stateMux);
}

/* LFR configuration ------------------------------------------------------- */

void controlLfrStartConfigured(void) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.lfrResetSeq = g_ctrl.lfrResetSeq + 1;
    g_ctrl.mode = CTRL_LFR;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlLfrStart(float kp, float ki, float kd, int baseSpeed) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.lfrCfg.kp = clampFloat(kp, 0.0f, 5.0f);
    g_ctrl.lfrCfg.ki = clampFloat(ki, 0.0f, 5.0f);
    g_ctrl.lfrCfg.kd = clampFloat(kd, 0.0f, 50.0f);
    g_ctrl.lfrSpeed = clampInt(baseSpeed, 0, 255);
    g_ctrl.lfrResetSeq = g_ctrl.lfrResetSeq + 1;
    g_ctrl.mode = CTRL_LFR;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlLfrSetGains(float kp, float ki, float kd) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.lfrCfg.kp = clampFloat(kp, 0.0f, 5.0f);
    g_ctrl.lfrCfg.ki = clampFloat(ki, 0.0f, 5.0f);
    g_ctrl.lfrCfg.kd = clampFloat(kd, 0.0f, 50.0f);
    portEXIT_CRITICAL(&g_stateMux);
}

void controlLfrSetGyro(float blend, float scale) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.lfrCfg.gyroBlend = clampFloat(blend, 0.0f, 1.0f);
    g_ctrl.lfrCfg.gyroScale = clampFloat(scale, 0.0f, 5.0f);
    portEXIT_CRITICAL(&g_stateMux);
}

void controlLfrSetBaseSpeed(int baseSpeed) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.lfrSpeed = clampInt(baseSpeed, 0, 255);
    portEXIT_CRITICAL(&g_stateMux);
}

void controlLfrGetConfig(PidConfig *cfgOut, int *speedOut) {
    portENTER_CRITICAL(&g_stateMux);
    if (cfgOut != NULL) *cfgOut = g_ctrl.lfrCfg;
    if (speedOut != NULL) *speedOut = g_ctrl.lfrSpeed;
    portEXIT_CRITICAL(&g_stateMux);
}

/* Maze line-follow configuration ----------------------------------------- */

void controlMazeStart(int startSpeed, int targetSpeed, float kp,
                      float ki, float kd) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.mazeCfg.kp = kp;
    g_ctrl.mazeCfg.ki = ki;
    g_ctrl.mazeCfg.kd = kd;
    g_ctrl.mazeStartSpeed = startSpeed;
    g_ctrl.mazeTargetSpeed = targetSpeed;
    g_ctrl.mazeResetSeq = g_ctrl.mazeResetSeq + 1;
    g_ctrl.mode = CTRL_MAZE_LINE;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlMazeResume(void) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.mode = CTRL_MAZE_LINE;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlMazeResetPid(void) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.mazeResetSeq = g_ctrl.mazeResetSeq + 1;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlMazeSetTargetSpeed(int targetSpeed) {
    portENTER_CRITICAL(&g_stateMux);
    g_ctrl.mazeTargetSpeed = targetSpeed;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlGetTelemetry(ControlTelemetry *out) {
    portENTER_CRITICAL(&g_stateMux);
    *out = g_telem;
    portEXIT_CRITICAL(&g_stateMux);
}

/* 1 kHz control tick (Core 1) -------------------------------------------- */

static void controlTick(uint32_t *loopUsOut, uint32_t *overrunOut) {
    /* Handle pending calibration request at the top of the tick. */
    bool startCal = false;
    portENTER_CRITICAL(&g_stateMux);
    if (g_ctrl.calibrationRequest) {
        g_ctrl.calibrationRequest = false;
        startCal = true;
    }
    portEXIT_CRITICAL(&g_stateMux);
    if (startCal) {
        sensorCalibrationStart(SENSOR_CALIBRATION_MS);
    }

    sensorTick();
    buttonsTick();

    float yawRate = 0.0f;
    bool gyroOk = gyroReadYawRate(&yawRate);

    /* Copy shared configuration atomically. */
    int mode;
    int openLeft, openRight;
    int lfrSpeed;
    PidConfig lfrCfg, mazeCfg;
    int mazeStart, mazeTarget;
    uint32_t lfrSeq, mazeSeq;

    portENTER_CRITICAL(&g_stateMux);
    mode = g_ctrl.mode;
    openLeft = g_ctrl.openLeft;
    openRight = g_ctrl.openRight;
    lfrSpeed = g_ctrl.lfrSpeed;
    lfrCfg = g_ctrl.lfrCfg;
    mazeCfg = g_ctrl.mazeCfg;
    mazeStart = g_ctrl.mazeStartSpeed;
    mazeTarget = g_ctrl.mazeTargetSpeed;
    lfrSeq = g_ctrl.lfrResetSeq;
    mazeSeq = g_ctrl.mazeResetSeq;
    portEXIT_CRITICAL(&g_stateMux);

    if (lfrSeq != g_lastLfrResetSeq) {
        g_lastLfrResetSeq = lfrSeq;
        gyroPidReset(&g_lfrPid);
    }
    if (mazeSeq != g_lastMazeResetSeq) {
        g_lastMazeResetSeq = mazeSeq;
        gyroPidReset(&g_mazePid);
        g_mazeSpeed = mazeStart;
        g_mazeRampTicks = 0;
    }

    float activeIntegral = 0.0f;

    switch (mode) {
        case CTRL_IDLE:
            applyMotors(0, 0);
            break;

        case CTRL_CALIBRATING:
            applyMotors(-CALIBRATION_SPIN_SPEED, CALIBRATION_SPIN_SPEED);
            if (sensorCalibrationDone()) {
                portENTER_CRITICAL(&g_stateMux);
                if (g_ctrl.mode == CTRL_CALIBRATING) {
                    g_ctrl.mode = CTRL_IDLE;
                    g_ctrl.calibrationDone = true;
                }
                portEXIT_CRITICAL(&g_stateMux);
                applyMotors(0, 0);
            }
            break;

        case CTRL_OPEN_LOOP:
            applyMotors(openLeft, openRight);
            break;

        case CTRL_LFR: {
            sensor_snapshot_t snap;
            sensorGetSnapshot(&snap);

            int error = SENSOR_POSITION_CENTER - snap.position;
            if (error < 500 && error > -500) error = 0;

            int pidv = gyroPidUpdate(&g_lfrPid, &lfrCfg, (float)error,
                                     yawRate, gyroOk);
            if (pidv < 15 && pidv > -15) pidv = 0;

            applyMotors(lfrSpeed - pidv, lfrSpeed + pidv);
            activeIntegral = g_lfrPid.integral;
            break;
        }

        case CTRL_MAZE_LINE: {
            sensor_snapshot_t snap;
            sensorGetSnapshot(&snap);

            float errorSum = 0.0f;
            int active = 0;

            for (unsigned i = 0; i < SENSOR_COUNT; i++) {
                if (snap.active_mask & (uint16_t)(1U << i)) {
                    errorSum +=
                        (float)g_mazeWeights[i] * (float)snap.value[i];
                    active++;
                }
            }

            if (g_mazeSpeed < mazeTarget) {
                if ((g_mazeRampTicks % MAZE_RAMP_INTERVAL_TICKS) == 0U) {
                    g_mazeSpeed++;
                }
                g_mazeRampTicks++;
            }

            /* If no sensor is active, hold the last motor output. */
            if (active == 0) {
                activeIntegral = g_mazePid.integral;
                break;
            }

            float error = errorSum / (float)active;
            int pidv = gyroPidUpdate(&g_mazePid, &mazeCfg, error, yawRate,
                                     gyroOk);

            int left = clampInt(g_mazeSpeed - pidv, -100, 255);
            int right = clampInt(g_mazeSpeed + pidv, -100, 255);
            applyMotors(left, right);
            activeIntegral = g_mazePid.integral;
            break;
        }

        default:
            applyMotors(0, 0);
            break;
    }

    uint32_t durUs = micros() - *loopUsOut;
    *loopUsOut = durUs;
    if (durUs > CONTROL_TICK_US) (*overrunOut)++;

    portENTER_CRITICAL(&g_stateMux);
    g_telem.mode = g_ctrl.mode;
    g_telem.left = g_appliedLeft;
    g_telem.right = g_appliedRight;
    g_telem.yawRateDps = yawRate;
    g_telem.gyroOk = gyroOk;
    g_telem.integral = activeIntegral;
    g_telem.calibrating = (g_ctrl.mode == CTRL_CALIBRATING);
    g_telem.calibrationDone = g_ctrl.calibrationDone;
    portEXIT_CRITICAL(&g_stateMux);
}

void controlTask(void *arg) {
    (void)arg;
    TickType_t lastWake = xTaskGetTickCount();

    uint32_t windowStartMs = millis();
    uint32_t windowTicks = 0;
    uint32_t windowUsMax = 0;
    uint32_t windowOverruns = 0;

    for (;;) {
        uint32_t t0 = micros();
        controlTick(&t0, &windowOverruns);
        uint32_t durUs = t0;
        if (durUs > windowUsMax) windowUsMax = durUs;
        windowTicks++;

        uint32_t nowMs = millis();
        if ((uint32_t)(nowMs - windowStartMs) >= 1000U) {
            uint32_t elapsed = (uint32_t)(nowMs - windowStartMs);
            float hz = elapsed > 0U
                           ? (float)windowTicks * 1000.0f / (float)elapsed
                           : 0.0f;
            portENTER_CRITICAL(&g_stateMux);
            g_telem.loopHz = hz;
            g_telem.loopUsMax = windowUsMax;
            g_telem.overruns += windowOverruns;
            g_telem.uptimeMs = nowMs;
            g_telem.sensorSeq = sensorGetSeq();
            portEXIT_CRITICAL(&g_stateMux);

            windowStartMs = nowMs;
            windowTicks = 0;
            windowUsMax = 0;
            windowOverruns = 0;
        }

        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(1));
    }
}
