#pragma once

#include <Arduino.h>
#include "config.h"

/* Thin compatibility layer over the ESP32 LEDC API (core 2.x vs 3.x). */
void pwmAttach(uint8_t pin, uint8_t channel, uint32_t freq, uint8_t resBits);
void pwmWrite(uint8_t pin, uint8_t channel, uint32_t duty);
void pwmTone(uint8_t pin, uint8_t channel, uint32_t freq);
