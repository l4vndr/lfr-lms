#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t freq;       /* Frequency in Hz (0 = silence) */
    uint16_t duration;   /* Duration in ms */
} note_t;

void buzzer_init(void);

/* Non-blocking helpers ---------------------------------------------------- */
void beep(void);                                          /* Short menu beep */
void buzzer_tone(uint16_t freq_hz, uint16_t duration_ms); /* Starts a tone */
void buzzer_noTone(void);                                 /* Stops output */

/*
 * Plays a note table asynchronously. The table must stay valid until playback
 * finishes (use static/const tables). A new tone or song replaces the old one.
 */
void play_song(const note_t *song, int len);
void playCBOTSound(void);

/* Call frequently from the main loop; advances tone/song timing. */
void buzzer_task(void);
