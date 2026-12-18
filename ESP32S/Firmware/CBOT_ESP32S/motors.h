#pragma once

#include <Arduino.h>
#include "config.h"

/* TB6612FNG dual motor driver. */
void motorInit(void);
void motorLeft(int s);
void motorRight(int s);
void motorStop(void);
