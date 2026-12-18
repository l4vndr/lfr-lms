#include "buzzer.h"

#include "pwm.h"

typedef enum {
    BZ_IDLE = 0,
    BZ_TONE,
    BZ_SONG_NOTE,
    BZ_SONG_GAP
} buzzer_state_t;

static buzzer_state_t g_bzState = BZ_IDLE;
static uint32_t g_bzPhaseEnd = 0;
static uint32_t g_bzGapMs = 0;
static const cbot_note_t *g_bzSong = NULL;
static int g_bzSongLen = 0;
static int g_bzSongIdx = 0;

static const cbot_note_t g_cbotNotes[] = {
    {330, 200}, {330, 200}, {392, 200}, {330, 200}, {440, 300},
    {392, 300}, {330, 200}, {262, 200}, {294, 200}, {330, 400}
};

static void buzzerOutputOff(void) {
    pwmWrite(PIN_BUZZER, BUZZER_CH, 0);
}

static void buzzerOutputStart(uint16_t freqHz) {
    if (freqHz == 0U) {
        buzzerOutputOff();
        return;
    }
    pwmTone(PIN_BUZZER, BUZZER_CH, freqHz);
}

void buzzerInit(void) {
    pinMode(PIN_BUZZER, OUTPUT);
    pwmAttach(PIN_BUZZER, BUZZER_CH, 2000, 10);
    g_bzState = BZ_IDLE;
    g_bzSong = NULL;
    g_bzSongLen = 0;
    g_bzSongIdx = 0;
    buzzerOutputOff();
}

void buzzerNoTone(void) {
    g_bzState = BZ_IDLE;
    g_bzSong = NULL;
    g_bzSongLen = 0;
    g_bzSongIdx = 0;
    buzzerOutputOff();
}

void buzzerTone(uint16_t freqHz, uint16_t durationMs) {
    g_bzSong = NULL;
    g_bzSongLen = 0;
    g_bzSongIdx = 0;
    if (durationMs == 0U) {
        buzzerNoTone();
        return;
    }
    buzzerOutputStart(freqHz);
    g_bzState = BZ_TONE;
    g_bzPhaseEnd = millis() + durationMs;
}

void beep(void) {
    buzzerTone(2000U, 60U);
}

void playSong(const cbot_note_t *song, int len) {
    if (song == NULL || len <= 0) {
        buzzerNoTone();
        return;
    }
    g_bzSong = song;
    g_bzSongLen = len;
    g_bzSongIdx = 0;
    const cbot_note_t *note = &g_bzSong[0];
    buzzerOutputStart(note->freq);
    g_bzGapMs = (uint32_t)note->duration / 10U;
    g_bzState = BZ_SONG_NOTE;
    g_bzPhaseEnd = millis() + note->duration;
}

void playCBOTSound(void) {
    playSong(g_cbotNotes,
             (int)(sizeof(g_cbotNotes) / sizeof(g_cbotNotes[0])));
}

void buzzerTask(void) {
    if (g_bzState == BZ_IDLE) return;
    uint32_t now = millis();
    if ((int32_t)(now - g_bzPhaseEnd) < 0) return;

    if (g_bzState == BZ_TONE) {
        buzzerOutputOff();
        g_bzState = BZ_IDLE;
        return;
    }
    if (g_bzState == BZ_SONG_NOTE) {
        buzzerOutputOff();
        g_bzState = BZ_SONG_GAP;
        g_bzPhaseEnd = now + g_bzGapMs;
        return;
    }

    g_bzSongIdx++;
    if (g_bzSong == NULL || g_bzSongIdx >= g_bzSongLen) {
        g_bzState = BZ_IDLE;
        g_bzSong = NULL;
        g_bzSongLen = 0;
        g_bzSongIdx = 0;
        return;
    }
    const cbot_note_t *note = &g_bzSong[g_bzSongIdx];
    buzzerOutputStart(note->freq);
    g_bzGapMs = (uint32_t)note->duration / 10U;
    g_bzState = BZ_SONG_NOTE;
    g_bzPhaseEnd = now + note->duration;
}
