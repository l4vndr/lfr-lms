#include "buttons.h"

#include <string.h>

static portMUX_TYPE g_btnMux = portMUX_INITIALIZER_UNLOCKED;

static button_state_t g_btn1;
static button_state_t g_btn2;
static volatile uint8_t g_btnEvents = 0;
static volatile bool g_btn1Down = false;
static volatile bool g_btn2Down = false;

static uint8_t buttonUpdate(button_state_t *b, bool raw, uint8_t pressEvt,
                            uint8_t releaseEvt, uint8_t repeatEvt) {
    uint8_t out = 0;

    if (raw != b->raw) {
        b->raw = raw;
        b->debounceMs = 0;
    } else if (b->debounceMs < BTN_DEBOUNCE_MS) {
        b->debounceMs++;
    }

    if (b->debounceMs >= BTN_DEBOUNCE_MS && b->stable != b->raw) {
        b->stable = b->raw;
        if (b->stable) {
            out |= pressEvt;
            b->heldMs = 0;
            b->repeatStarted = false;
        } else {
            out |= releaseEvt;
        }
    }

    if (b->stable && b->raw) {
        b->heldMs++;
        if (b->heldMs >= BTN_REPEAT_DELAY_MS) {
            uint32_t sinceDelay = b->heldMs - BTN_REPEAT_DELAY_MS;
            if (!b->repeatStarted || (sinceDelay % BTN_REPEAT_RATE_MS) == 0U) {
                b->repeatStarted = true;
                if (sinceDelay == 0U ||
                    (sinceDelay % BTN_REPEAT_RATE_MS) == 0U) {
                    out |= repeatEvt;
                }
            }
        }
    }
    return out;
}

void buttonsInit(void) {
    pinMode(PIN_BTN1, INPUT_PULLUP);
    pinMode(PIN_BTN2, INPUT_PULLUP);
    memset(&g_btn1, 0, sizeof(g_btn1));
    memset(&g_btn2, 0, sizeof(g_btn2));
    g_btnEvents = 0;
    g_btn1Down = false;
    g_btn2Down = false;
}

void buttonsTick(void) {
    bool raw1 = (digitalRead(PIN_BTN1) == LOW);
    bool raw2 = (digitalRead(PIN_BTN2) == LOW);

    uint8_t ev = 0;
    ev |= buttonUpdate(&g_btn1, raw1, BTN_EVT_BTN1_PRESS,
                       BTN_EVT_BTN1_RELEASE, BTN_EVT_BTN1_REPEAT);
    ev |= buttonUpdate(&g_btn2, raw2, BTN_EVT_BTN2_PRESS,
                       BTN_EVT_BTN2_RELEASE, BTN_EVT_BTN2_REPEAT);

    g_btn1Down = g_btn1.stable;
    g_btn2Down = g_btn2.stable;

    if (ev != 0U) {
        portENTER_CRITICAL(&g_btnMux);
        g_btnEvents |= ev;
        portEXIT_CRITICAL(&g_btnMux);
    }
}

bool buttonsBtn1Down(void) { return g_btn1Down; }
bool buttonsBtn2Down(void) { return g_btn2Down; }

uint8_t buttonsTakeEvents(void) {
    portENTER_CRITICAL(&g_btnMux);
    uint8_t out = g_btnEvents;
    g_btnEvents = 0;
    portEXIT_CRITICAL(&g_btnMux);
    return out;
}
