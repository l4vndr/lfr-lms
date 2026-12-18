#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>

/* Creates the mutex that serializes access to the shared I2C bus (OLED on
 * Core 0, MPU6050 on Core 1). Call once before any I2C traffic. */
void i2cBusInit(void);

bool i2cLock(TickType_t timeout);
void i2cUnlock(void);
