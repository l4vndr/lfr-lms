#pragma once

#include <Arduino.h>

/* Wi-Fi station/SoftAP, HTTP dashboard + JSON API, serial log drain. */
void netTask(void *arg);
