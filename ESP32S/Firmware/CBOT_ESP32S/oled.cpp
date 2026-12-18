#include "oled.h"

#include <Wire.h>
#include <string.h>
#include <U8g2lib.h>

#include "i2c_bus.h"

/* Full framebuffer in U8g2's page layout (8 pages x 128 columns). */
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C g_u8g2(
    U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);

void oledInit(void) {
    g_u8g2.setI2CAddress(OLED_I2C_ADDR << 1);
    g_u8g2.setBusClock(400000);
    g_u8g2.begin();
    g_u8g2.setFont(u8g2_font_6x10_tf);
    g_u8g2.setDrawColor(1);
    oledFill(0);
}

void oledFill(uint8_t color) {
    memset(g_u8g2.getBufferPtr(), color ? 0xFF : 0x00,
           (size_t)OLED_WIDTH * OLED_HEIGHT / 8U);
}

void oledHLine(int x1, int x2, int y, bool white) {
    if (x1 > x2) { int t = x1; x1 = x2; x2 = t; }
    g_u8g2.setDrawColor(white ? 1 : 0);
    g_u8g2.drawHLine(x1, y, x2 - x1 + 1);
}

void oledVLine(int x, int y1, int y2, bool white) {
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; }
    g_u8g2.setDrawColor(white ? 1 : 0);
    g_u8g2.drawVLine(x, y1, y2 - y1 + 1);
}

void oledWriteString(const char *str, int x, int y, bool white) {
    if (str == NULL) return;
    g_u8g2.setDrawColor(white ? 1 : 0);
    g_u8g2.drawStr(x, y + (int)g_u8g2.getAscent(), str);
}

/* Chunked non-blocking frame transfer state machine. We still drive the
 * transfer ourselves instead of calling U8g2::sendBuffer(): U8g2 sends all
 * pages back-to-back, which would hold (or repeatedly reacquire) the shared
 * I2C bus long enough to starve the 1 kHz gyro/control task. */
static bool g_oledFrameActive = false;
static uint8_t g_oledPage = 0;
static uint8_t g_oledCol = 0;
static bool g_oledNeedCmd = false;

bool oledIsBusy(void) { return g_oledFrameActive; }

bool oledStartFrame(void) {
    if (g_oledFrameActive) return false;
    g_oledFrameActive = true;
    g_oledPage = 0;
    g_oledCol = 0;
    g_oledNeedCmd = true;
    return true;
}

void oledTask(void) {
    if (!g_oledFrameActive) return;
    if (!i2cLock(pdMS_TO_TICKS(5))) return;

    if (g_oledNeedCmd) {
        Wire.beginTransmission(OLED_I2C_ADDR);
        Wire.write(0x00);
        Wire.write((uint8_t)(0xB0U | g_oledPage));
        Wire.write(0x00);
        Wire.write(0x10);
        Wire.endTransmission();
        g_oledNeedCmd = false;
        i2cUnlock();
        return;
    }

    uint8_t remaining = (uint8_t)(OLED_WIDTH - g_oledCol);
    uint8_t len = (remaining > OLED_CHUNK_BYTES) ? OLED_CHUNK_BYTES : remaining;
    const uint8_t *buf = g_u8g2.getBufferPtr();

    Wire.beginTransmission(OLED_I2C_ADDR);
    Wire.write(0x40);
    Wire.write(&buf[(uint16_t)g_oledPage * OLED_WIDTH + g_oledCol], len);
    Wire.endTransmission();
    i2cUnlock();

    g_oledCol = (uint8_t)(g_oledCol + len);
    if (g_oledCol >= OLED_WIDTH) {
        g_oledCol = 0;
        g_oledPage++;
        if (g_oledPage >= (OLED_HEIGHT / 8)) {
            g_oledFrameActive = false;
        } else {
            g_oledNeedCmd = true;
        }
    }
}
