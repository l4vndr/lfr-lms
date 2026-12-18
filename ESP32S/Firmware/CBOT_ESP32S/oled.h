#pragma once

#include <Arduino.h>
#include "config.h"

/* U8g2-backed SSD1306 framebuffer. Drawing is done with U8g2; the frame is
 * flushed over the shared I2C bus in small non-blocking chunks so the 1 kHz
 * control task can keep reading the MPU6050. */
void oledInit(void);
void oledFill(uint8_t color);
void oledHLine(int x1, int x2, int y, bool white);
void oledVLine(int x, int y1, int y2, bool white);
void oledWriteString(const char *str, int x, int y, bool white);
bool oledIsBusy(void);
bool oledStartFrame(void);
void oledTask(void);
