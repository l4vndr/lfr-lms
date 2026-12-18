#include "status_led.h"
#include "main.h"

static uint8_t blink_cycles_left = 0;
static bool blink_phase_on = false;
static uint16_t blink_on_ms = 0;
static uint16_t blink_off_ms = 0;
static uint32_t blink_next_tick = 0;
static bool blink_end_on = false;

static void led_write(bool on) {
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                      on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void status_led_init(void) {
    blink_cycles_left = 0;
    led_write(false);
}

void status_led_on(void) {
    blink_cycles_left = 0;
    led_write(true);
}

void status_led_off(void) {
    blink_cycles_left = 0;
    led_write(false);
}

void status_led_blink_start(uint8_t count, uint16_t on_ms, uint16_t off_ms,
                            bool end_on) {
    if (count == 0U) {
        led_write(end_on);
        blink_cycles_left = 0;
        return;
    }

    blink_cycles_left = count;
    blink_phase_on = true;
    blink_on_ms = on_ms;
    blink_off_ms = off_ms;
    blink_end_on = end_on;
    blink_next_tick = HAL_GetTick() + on_ms;
    led_write(true);
}

void status_led_task(void) {
    if (blink_cycles_left == 0U) {
        return;
    }

    uint32_t now = HAL_GetTick();
    if ((int32_t)(now - blink_next_tick) < 0) {
        return;
    }

    if (blink_phase_on) {
        led_write(false);
        blink_phase_on = false;
        blink_next_tick = now + blink_off_ms;
    } else {
        blink_cycles_left--;
        if (blink_cycles_left == 0U) {
            led_write(blink_end_on);
        } else {
            led_write(true);
            blink_phase_on = true;
            blink_next_tick = now + blink_on_ms;
        }
    }
}
