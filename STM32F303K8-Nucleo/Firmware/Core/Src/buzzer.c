#include "buzzer.h"
#include "main.h"

extern TIM_HandleTypeDef htim17;

/*
 * TIM17 is clocked from 64 MHz APB2 with prescaler 63 -> 1 MHz counter.
 * Non-blocking state machine: main loop calls buzzer_task() to advance notes.
 */

typedef enum {
    BZ_IDLE = 0,
    BZ_TONE,
    BZ_SONG_NOTE,
    BZ_SONG_GAP
} buzzer_state_t;

static buzzer_state_t bz_state = BZ_IDLE;
static bool bz_output_running = false;
static uint32_t bz_phase_end = 0;
static uint32_t bz_gap_ms = 0;

static const note_t *bz_song = 0;
static int bz_song_len = 0;
static int bz_song_idx = 0;

static const note_t cbot_notes[] = {
    {330, 200}, {330, 200}, {392, 200}, {330, 200}, {440, 300},
    {392, 300}, {330, 200}, {262, 200}, {294, 200}, {330, 400}
};

static void buzzer_output_off(void) {
    if (bz_output_running) {
        HAL_TIM_PWM_Stop(&htim17, TIM_CHANNEL_1);
        bz_output_running = false;
    }
    __HAL_TIM_SET_COMPARE(&htim17, TIM_CHANNEL_1, 0);
}

static void buzzer_output_start(uint16_t freq_hz) {
    if (freq_hz == 0U) {
        buzzer_output_off();
        return;
    }

    uint32_t arr = (1000000UL / freq_hz) - 1UL;
    if (arr > 0xFFFFUL) {
        arr = 0xFFFFUL;
    }

    __HAL_TIM_SET_AUTORELOAD(&htim17, arr);
    __HAL_TIM_SET_COMPARE(&htim17, TIM_CHANNEL_1, arr / 2U);

    if (!bz_output_running) {
        if (HAL_TIM_PWM_Start(&htim17, TIM_CHANNEL_1) == HAL_OK) {
            bz_output_running = true;
        }
    }
}

void buzzer_init(void) {
    bz_state = BZ_IDLE;
    bz_song = 0;
    bz_song_len = 0;
    bz_song_idx = 0;
    buzzer_output_off();
}

void beep(void) {
    buzzer_tone(2000U, 60U);
}

void buzzer_tone(uint16_t freq_hz, uint16_t duration_ms) {
    bz_song = 0;
    bz_song_len = 0;
    bz_song_idx = 0;

    if (duration_ms == 0U) {
        buzzer_noTone();
        return;
    }

    buzzer_output_start(freq_hz);
    bz_state = BZ_TONE;
    bz_phase_end = HAL_GetTick() + duration_ms;
}

void buzzer_noTone(void) {
    bz_state = BZ_IDLE;
    bz_song = 0;
    bz_song_len = 0;
    bz_song_idx = 0;
    buzzer_output_off();
}

void play_song(const note_t *song, int len) {
    if (song == 0 || len <= 0) {
        buzzer_noTone();
        return;
    }

    bz_song = song;
    bz_song_len = len;
    bz_song_idx = 0;

    const note_t *note = &bz_song[bz_song_idx];
    buzzer_output_start(note->freq);
    bz_gap_ms = (uint32_t)note->duration / 10U;
    bz_state = BZ_SONG_NOTE;
    bz_phase_end = HAL_GetTick() + note->duration;
}

void playCBOTSound(void) {
    play_song(cbot_notes, (int)(sizeof(cbot_notes) / sizeof(cbot_notes[0])));
}

void buzzer_task(void) {
    if (bz_state == BZ_IDLE) {
        return;
    }

    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - bz_phase_end) < 0) {
        return;
    }

    if (bz_state == BZ_TONE) {
        buzzer_output_off();
        bz_state = BZ_IDLE;
        return;
    }

    if (bz_state == BZ_SONG_NOTE) {
        buzzer_output_off();
        bz_state = BZ_SONG_GAP;
        bz_phase_end = now + bz_gap_ms;
        return;
    }

    /* Song gap finished: advance to the next note. */
    bz_song_idx++;
    if (bz_song == 0 || bz_song_idx >= bz_song_len) {
        bz_state = BZ_IDLE;
        bz_song = 0;
        bz_song_len = 0;
        bz_song_idx = 0;
        return;
    }

    const note_t *note = &bz_song[bz_song_idx];
    buzzer_output_start(note->freq);
    bz_gap_ms = (uint32_t)note->duration / 10U;
    bz_state = BZ_SONG_NOTE;
    bz_phase_end = now + note->duration;
}
