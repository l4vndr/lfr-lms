#pragma once

#include <Arduino.h>
#include "config.h"

typedef struct {
    float kp;
    float ki;
    float kd;
    float gyroBlend;   /* 0..1 weight of gyro-derived derivative */
    float gyroScale;   /* error units per tick per deg/s */
} PidConfig;

typedef struct {
    float integral;
    float prevError;
} GyroPidState;

/* Gyro-damped PID: fuses IR derivative with MPU6050 yaw rate. */
void gyroPidReset(GyroPidState *s);
int gyroPidUpdate(GyroPidState *s, const PidConfig *cfg, float error,
                  float yawRateDps, bool gyroValid);
