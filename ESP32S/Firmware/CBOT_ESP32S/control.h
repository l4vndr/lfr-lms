#pragma once

#include <Arduino.h>
#include "config.h"
#include "pid.h"
#include "sensor.h"

typedef enum {
    CTRL_IDLE = 0,
    CTRL_CALIBRATING,
    CTRL_OPEN_LOOP,
    CTRL_LFR,
    CTRL_MAZE_LINE
} ControlMode;

typedef struct {
    volatile int mode;
    volatile int openLeft;
    volatile int openRight;
    volatile bool calibrationDone;
    volatile bool calibrationRequest;
    PidConfig lfrCfg;
    volatile int lfrSpeed;
    volatile uint32_t lfrResetSeq;
    PidConfig mazeCfg;
    volatile int mazeStartSpeed;
    volatile int mazeTargetSpeed;
    volatile uint32_t mazeResetSeq;
} SharedControl;

typedef struct {
    int mode;
    int left;
    int right;
    float yawRateDps;
    bool gyroOk;
    float integral;
    float loopHz;
    uint32_t loopUsMax;
    uint32_t overruns;
    uint32_t uptimeMs;
    bool calibrating;
    bool calibrationDone;
    uint32_t sensorSeq;
} ControlTelemetry;

/* Control state shared with the UI and network tasks. */
void controlInit(void);
void controlStartCalibration(void);
bool controlIsCalibrating(void);
bool controlCalibrationDone(void);
void controlStop(void);
void controlSetOpenLoop(int left, int right);

/* LFR configuration */
void controlLfrStartConfigured(void);
void controlLfrStart(float kp, float ki, float kd, int baseSpeed);
void controlLfrSetGains(float kp, float ki, float kd);
void controlLfrSetGyro(float blend, float scale);
void controlLfrSetBaseSpeed(int baseSpeed);
void controlLfrGetConfig(PidConfig *cfgOut, int *speedOut);

/* LMS maze-line configuration */
void controlMazeStart(int startSpeed, int targetSpeed, float kp, float ki,
                      float kd);
void controlMazeResume(void);
void controlMazeResetPid(void);
void controlMazeSetTargetSpeed(int targetSpeed);

void controlGetTelemetry(ControlTelemetry *out);
void controlTask(void *arg);
