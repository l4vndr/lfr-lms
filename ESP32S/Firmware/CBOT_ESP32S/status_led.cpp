#include "status_led.h"

static uint8_t g_blinkCyclesLeft = 0;
static bool g_blinkPhaseOn = false;
static uint16_t g_blinkOnMs = 0;
static uint16_t g_blinkOffMs = 0;
static uint32_t g_blinkNextTick = 0;
static bool g_blinkEndOn = false;

static void ledWrite(bool on) {
    digitalWrite(PIN_LED, on ? HIGH : LOW);
}

void statusLedInit(void) {
    pinMode(PIN_LED, OUTPUT);
    g_blinkCyclesLeft = 0;
    ledWrite(false);
}

void statusLedOn(void) {
    g_blinkCyclesLeft = 0;
    ledWrite(true);
}

void statusLedOff(void) {
    g_blinkCyclesLeft = 0;
    ledWrite(false);
}

void statusLedBlinkStart(uint8_t count, uint16_t onMs,
                         uint16_t offMs, bool endOn) {
    if (count == 0U) {
        ledWrite(endOn);
        g_blinkCyclesLeft = 0;
        return;
    }
    g_blinkCyclesLeft = count;
    g_blinkPhaseOn = true;
    g_blinkOnMs = onMs;
    g_blinkOffMs = offMs;
    g_blinkEndOn = endOn;
    g_blinkNextTick = millis() + onMs;
    ledWrite(true);
}

void statusLedTask(void) {
    if (g_blinkCyclesLeft == 0U) return;
    uint32_t now = millis();
    if ((int32_t)(now - g_blinkNextTick) < 0) return;

    if (g_blinkPhaseOn) {
        ledWrite(false);
        g_blinkPhaseOn = false;
        g_blinkNextTick = now + g_blinkOffMs;
    } else {
        g_blinkCyclesLeft--;
        if (g_blinkCyclesLeft == 0U) {
            ledWrite(g_blinkEndOn);
        } else {
            ledWrite(true);
            g_blinkPhaseOn = true;
            g_blinkNextTick = now + g_blinkOnMs;
        }
    }
}
