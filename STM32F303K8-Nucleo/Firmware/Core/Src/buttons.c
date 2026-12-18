#include "buttons.h"
#include "main.h"

/*
 * Active-low buttons with 1 ms interrupt-driven debouncing and optional
 * hold-to-repeat events. This module is polled from the control tick, so button
 * presses are never missed while the main loop is busy with the OLED.
 */

typedef struct {
    bool raw;
    bool stable;
    uint16_t debounce_ms;
    uint32_t held_ms;
    bool repeat_started;
} button_state_t;

static button_state_t btn1;
static button_state_t btn2;
static volatile uint8_t events = 0;

static bool read_active_low(GPIO_TypeDef *port, uint16_t pin) {
    return HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_RESET;
}

static void update_button(button_state_t *b, bool raw, uint8_t press_evt,
                          uint8_t release_evt, uint8_t repeat_evt) {
    if (raw != b->raw) {
        b->raw = raw;
        b->debounce_ms = 0;
    } else if (b->debounce_ms < BTN_DEBOUNCE_MS) {
        b->debounce_ms++;
    }

    if (b->debounce_ms >= BTN_DEBOUNCE_MS && b->stable != b->raw) {
        b->stable = b->raw;
        if (b->stable) {
            events |= press_evt;
            b->held_ms = 0;
            b->repeat_started = false;
        } else {
            events |= release_evt;
        }
    }

    if (b->stable && b->raw) {
        b->held_ms++;
        if (b->held_ms >= BTN_REPEAT_DELAY_MS) {
            uint32_t since_delay = b->held_ms - BTN_REPEAT_DELAY_MS;
            if (!b->repeat_started || (since_delay % BTN_REPEAT_RATE_MS) == 0U) {
                b->repeat_started = true;
                if (since_delay == 0U ||
                    (since_delay % BTN_REPEAT_RATE_MS) == 0U) {
                    events |= repeat_evt;
                }
            }
        }
    }
}

void buttons_init(void) {
    btn1 = (button_state_t){0};
    btn2 = (button_state_t){0};
    events = 0;
}

void buttons_tick(void) {
    update_button(&btn1, read_active_low(BTN1_GPIO_Port, BTN1_Pin),
                  BTN_EVT_BTN1_PRESS, BTN_EVT_BTN1_RELEASE,
                  BTN_EVT_BTN1_REPEAT);
    update_button(&btn2, read_active_low(BTN2_GPIO_Port, BTN2_Pin),
                  BTN_EVT_BTN2_PRESS, BTN_EVT_BTN2_RELEASE,
                  BTN_EVT_BTN2_REPEAT);
}

bool buttons_btn1_down(void) {
    return btn1.stable;
}

bool buttons_btn2_down(void) {
    return btn2.stable;
}

uint8_t buttons_take_events(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint8_t out = events;
    events = 0;
    if (primask == 0U) {
        __enable_irq();
    }
    return out;
}
