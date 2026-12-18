#include "ui.h"

#include <stdio.h>

#include "ssd1306.h"
#include "ssd1306_conf.h"
#include "ssd1306_fonts.h"

/*
 * OLED UI. All drawing happens in the local frame buffer; ssd1306_UpdateScreen()
 * starts an interrupt-driven I2C transfer and returns immediately. Every
 * draw/update function checks ui_is_busy() so the main loop never blocks on the
 * display and never modifies the frame buffer while it is being transmitted.
 */

static void draw_string(const char *str, SSD1306_Font_t font,
                        SSD1306_COLOR color) {
    ssd1306_WriteString((char *)str, font, color);
}

bool ui_is_busy(void) {
    return ssd1306_IsBusy();
}

void ui_init(void) {
    ssd1306_Init();
    if (ui_is_busy()) {
        return;
    }

    ssd1306_Fill(Black);
    ssd1306_SetCursor((SSD1306_WIDTH / 2) - 11 * 3,
                      (SSD1306_HEIGHT / 2) - 9);
    draw_string("C-BOT", Font_11x18, White);
    ssd1306_UpdateScreen();
}

void ui_message(const char *msg) {
    if (ui_is_busy()) {
        return;
    }

    ssd1306_Fill(Black);
    ssd1306_SetCursor(0, 25);
    draw_string(msg, Font_7x10, White);
    ssd1306_UpdateScreen();
}

void ui_message_lines(const char *line1, const char *line2) {
    if (ui_is_busy()) {
        return;
    }

    ssd1306_Fill(Black);
    ssd1306_SetCursor(0, 16);
    draw_string(line1, Font_7x10, White);
    ssd1306_SetCursor(0, 32);
    draw_string(line2, Font_7x10, White);
    ssd1306_UpdateScreen();
}

void ui_show_menu(int selection) {
    if (ui_is_busy()) {
        return;
    }

    ssd1306_Fill(Black);
    ssd1306_SetCursor(0, 0);
    draw_string("C-BOT MENU", Font_7x10, White);

    ssd1306_SetCursor(10, 20);
    draw_string(selection == 0 ? "> LFR" : "  LFR", Font_7x10, White);

    ssd1306_SetCursor(10, 35);
    draw_string(selection == 1 ? "> LMS" : "  LMS", Font_7x10, White);

    ssd1306_SetCursor(0, 54);
    draw_string("B1:Move B2:Enter", Font_6x8, White);

    ssd1306_UpdateScreen();
}

void ui_show_pid(const pid_t *pid, int mode, int position, int speed) {
    if (ui_is_busy()) {
        return;
    }

    char buf[32];

    int kp_i = (int)(pid->kp * 1000.0f);
    int kd_i = (int)(pid->kd * 1000.0f);
    int kp_abs = (kp_i < 0) ? -kp_i : kp_i;
    int kd_abs = (kd_i < 0) ? -kd_i : kd_i;

    ssd1306_Fill(Black);

    snprintf(buf, sizeof(buf), "KP:%s%d.%03d", (kp_i < 0) ? "-" : "",
             kp_abs / 1000, kp_abs % 1000);
    ssd1306_SetCursor(0, 0);
    draw_string(buf, Font_7x10, White);

    snprintf(buf, sizeof(buf), "KD:%s%d.%03d", (kd_i < 0) ? "-" : "",
             kd_abs / 1000, kd_abs % 1000);
    ssd1306_SetCursor(64, 0);
    draw_string(buf, Font_7x10, White);

    snprintf(buf, sizeof(buf), "SPD:%d", speed);
    ssd1306_SetCursor(0, 12);
    draw_string(buf, Font_7x10, White);

    static const char *const mode_str[] = {"KP", "KD", "SPD"};
    if (mode < 0 || mode > 2) {
        mode = 0;
    }

    ssd1306_SetCursor(80, 12);
    draw_string(mode_str[mode], Font_7x10, White);

    snprintf(buf, sizeof(buf), "POS:%d", position);
    ssd1306_SetCursor(0, 24);
    draw_string(buf, Font_7x10, White);

    int bar_y = 45;

    for (int x = 0; x < 128; x++) {
        ssd1306_DrawPixel((uint8_t)x, (uint8_t)bar_y, White);
    }

    for (int y = bar_y - 3; y <= bar_y + 3; y++) {
        ssd1306_DrawPixel(64, (uint8_t)y, White);
    }

    int x = (position * 127) / 15000;
    if (x < 0) {
        x = 0;
    } else if (x > 127) {
        x = 127;
    }

    for (int y = bar_y - 6; y <= bar_y + 6; y++) {
        ssd1306_DrawPixel((uint8_t)x, (uint8_t)y, White);
    }

    ssd1306_SetCursor(0, 56);
    draw_string("B1+B2 Hold: Menu", Font_6x8, White);

    ssd1306_UpdateScreen();
}

void ui_show_sensors(const sensor_snapshot_t *snapshot) {
    if (ui_is_busy()) {
        return;
    }

    ssd1306_Fill(Black);

    const uint8_t barWidth = SSD1306_WIDTH / 16; /* 8 px */
    const uint8_t barHeight = 32;

    for (int i = 0; i < 16; i++) {
        uint8_t x1 = (uint8_t)(i * barWidth);
        uint8_t x2 = (uint8_t)(x1 + barWidth - 1);
        uint8_t y1 = 0;
        uint8_t y2 = (uint8_t)(barHeight - 1);

        if (snapshot->active_mask & (uint16_t)(1U << i)) {
            ssd1306_FillRectangle(x1, y1, x2, y2, White);
        } else {
            ssd1306_DrawRectangle(x1, y1, x2, y2, White);
        }
    }

    ssd1306_UpdateScreen();
}
