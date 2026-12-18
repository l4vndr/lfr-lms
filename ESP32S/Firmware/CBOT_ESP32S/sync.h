#pragma once

#include <freertos/FreeRTOS.h>

/* Shared critical-section lock protecting the public sensor snapshot and the
 * shared control state. Declared here so the sensor and control modules can
 * both use it without depending on each other. */
extern portMUX_TYPE g_stateMux;
