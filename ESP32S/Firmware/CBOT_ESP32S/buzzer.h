#pragma once

#include <Arduino.h>
#include "config.h"

typedef struct {
    uint16_t freq;
    uint16_t duration;
} cbot_note_t;

/* Non-blocking buzzer tone / melody scheduler. */
void buzzerInit(void);
void buzzerNoTone(void);
void buzzerTone(uint16_t freqHz, uint16_t durationMs);
void beep(void);
void playSong(const cbot_note_t *song, int len);
void playCBOTSound(void);
void buzzerTask(void);
