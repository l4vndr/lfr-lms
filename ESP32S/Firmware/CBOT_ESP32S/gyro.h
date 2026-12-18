#pragma once

#include <Arduino.h>

/* MPU6050 Z-axis yaw-rate reader (shared I2C bus). */
void gyroInit(void);
bool gyroReadYawRate(float *dpsOut);
