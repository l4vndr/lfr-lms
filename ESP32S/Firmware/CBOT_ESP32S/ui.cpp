#include "ui.h"

#include <math.h>
#include <stdio.h>

#include "oled.h"
#include "util.h"

bool uiIsBusy(void) { return oledIsBusy(); }

bool uiMessageLines(const char *line1, const char *line2) {
    if (uiIsBusy()) return false;
    oledFill(false);
    oledWriteString(line1, 0, 16, true);
    oledWriteString(line2, 0, 32, true);
    return oledStartFrame();
}

bool uiShowMenu(int selection) {
    if (uiIsBusy()) return false;
    oledFill(false);
    oledWriteString("C-BOT MENU", 0, 0, true);
    oledWriteString(selection == 0 ? "> LFR" : "  LFR", 10, 20, true);
    oledWriteString(selection == 1 ? "> LMS" : "  LMS", 10, 35, true);
    oledWriteString("B1:Move B2:Enter", 0, 54, true);
    return oledStartFrame();
}

bool uiShowPid(const PidConfig *cfg, int mode, int position, int speed,
               float yawDps, bool gyroOk) {
    if (uiIsBusy()) return false;

    char buf[24];
    int kpI = (int)lroundf(cfg->kp * 1000.0f);
    int kdI = (int)lroundf(cfg->kd * 1000.0f);
    int kpAbs = (kpI < 0) ? -kpI : kpI;
    int kdAbs = (kdI < 0) ? -kdI : kdI;

    oledFill(false);

    snprintf(buf, sizeof(buf), "KP:%s%d.%03d", (kpI < 0) ? "-" : "",
             kpAbs / 1000, kpAbs % 1000);
    oledWriteString(buf, 0, 0, true);

    snprintf(buf, sizeof(buf), "KD:%s%d.%03d", (kdI < 0) ? "-" : "",
             kdAbs / 1000, kdAbs % 1000);
    oledWriteString(buf, 64, 0, true);

    snprintf(buf, sizeof(buf), "SPD:%d", speed);
    oledWriteString(buf, 0, 12, true);

    static const char *const modeStr[] = {"KP", "KD", "SPD"};
    if (mode < 0 || mode > 2) mode = 0;
    oledWriteString(modeStr[mode], 84, 12, true);

    snprintf(buf, sizeof(buf), "POS:%d", position);
    oledWriteString(buf, 0, 24, true);

    if (gyroOk) {
        snprintf(buf, sizeof(buf), "GZ:%d", (int)yawDps);
    } else {
        snprintf(buf, sizeof(buf), "GZ:--");
    }
    oledWriteString(buf, 77, 24, true);

    const int barY = 45;
    oledHLine(0, 127, barY, true);
    oledVLine(64, barY - 3, barY + 3, true);

    int x = (position * 127) / 15000;
    x = clampInt(x, 0, 127);
    oledVLine(x, barY - 6, barY + 6, true);

    oledWriteString("B1+B2: Menu", 0, 54, true);
    return oledStartFrame();
}
