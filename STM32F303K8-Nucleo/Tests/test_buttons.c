#include "buttons.h"
#include "main.h"
#include "test_common.h"

GPIO_TypeDef test_gpio_port;

static bool btn1_pin_high = true;
static bool btn2_pin_high = true;

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin) {
    (void)GPIOx;
    bool high = (GPIO_Pin == BTN1_Pin) ? btn1_pin_high : btn2_pin_high;
    return high ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

static void ticks(unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        buttons_tick();
    }
}

static void set_btn1(bool pressed) {
    btn1_pin_high = !pressed;
}

static void set_btn2(bool pressed) {
    btn2_pin_high = !pressed;
}

static void reset_buttons(void) {
    btn1_pin_high = true;
    btn2_pin_high = true;
    buttons_init();
    ticks(BTN_DEBOUNCE_MS + 1U);
    buttons_take_events();
}

static void test_debounced_press_and_release(void) {
    reset_buttons();
    CHECK(!buttons_btn1_down());
    CHECK_INT(buttons_take_events(), 0);

    set_btn1(true);
    ticks(BTN_DEBOUNCE_MS);
    CHECK(!buttons_btn1_down());
    CHECK_INT(buttons_take_events(), 0);

    ticks(1U);
    CHECK(buttons_btn1_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_PRESS);
    CHECK_INT(buttons_take_events(), 0);

    set_btn1(false);
    ticks(BTN_DEBOUNCE_MS);
    CHECK(buttons_btn1_down());
    CHECK_INT(buttons_take_events(), 0);

    ticks(1U);
    CHECK(!buttons_btn1_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_RELEASE);
}

static void test_contact_bounce_is_ignored(void) {
    reset_buttons();

    set_btn1(true);
    ticks(BTN_DEBOUNCE_MS - 5U);
    set_btn1(false);
    ticks(3U);
    set_btn1(true);
    ticks(BTN_DEBOUNCE_MS);
    CHECK(!buttons_btn1_down());
    CHECK_INT(buttons_take_events(), 0);

    ticks(1U);
    CHECK(buttons_btn1_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_PRESS);
}

static void test_hold_repeat_timing(void) {
    reset_buttons();

    set_btn1(true);
    ticks(BTN_DEBOUNCE_MS + 1U);
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_PRESS);

    /* The press tick counts as held tick 1. */
    ticks(BTN_REPEAT_DELAY_MS - 2U);
    CHECK_INT(buttons_take_events(), 0);

    ticks(1U);
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_REPEAT);

    ticks(BTN_REPEAT_RATE_MS - 1U);
    CHECK_INT(buttons_take_events(), 0);

    ticks(1U);
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_REPEAT);

    set_btn1(false);
    ticks(BTN_DEBOUNCE_MS + 1U);
    CHECK(!buttons_btn1_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_RELEASE);
}

static void test_buttons_are_independent(void) {
    reset_buttons();

    set_btn2(true);
    ticks(BTN_DEBOUNCE_MS + 1U);
    CHECK(!buttons_btn1_down());
    CHECK(buttons_btn2_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN2_PRESS);

    set_btn1(true);
    ticks(BTN_DEBOUNCE_MS + 1U);
    CHECK(buttons_btn1_down());
    CHECK(buttons_btn2_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN1_PRESS);

    set_btn2(false);
    ticks(BTN_DEBOUNCE_MS + 1U);
    CHECK(buttons_btn1_down());
    CHECK(!buttons_btn2_down());
    CHECK_INT(buttons_take_events(), BTN_EVT_BTN2_RELEASE);
}

int main(void) {
    test_debounced_press_and_release();
    test_contact_bounce_is_ignored();
    test_hold_repeat_timing();
    test_buttons_are_independent();
    TEST_SUMMARY();
}
