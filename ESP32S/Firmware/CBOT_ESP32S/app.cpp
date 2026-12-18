#include "app.h"

#include "buttons.h"
#include "buzzer.h"
#include "config.h"
#include "control.h"
#include "lfr.h"
#include "lms.h"
#include "log.h"
#include "oled.h"
#include "status_led.h"
#include "ui.h"

static volatile app_state_t g_appState = APP_MENU;
static int g_menuSelection = 0;
static bool g_menuDirty = true;

int appGetState(void) { return (int)g_appState; }

static void menuTask(void) {
    uint8_t ev = buttonsTakeEvents();

    if (ev & BTN_EVT_BTN1_PRESS) {
        g_menuSelection = (g_menuSelection + 1) % 2;
        beep();
        g_menuDirty = true;
    }

    if (ev & BTN_EVT_BTN2_PRESS) {
        beep();
        if (g_menuSelection == 0) {
            lfrInit();
            g_appState = APP_LFR;
        } else {
            lmsInit();
            g_appState = APP_LMS;
        }
        return;
    }

    if (g_menuDirty && !uiIsBusy()) {
        if (uiShowMenu(g_menuSelection)) g_menuDirty = false;
    }
}

void appInit(void) {
    oledInit();
    oledFill(false);
    oledWriteString("C-BOT", 46, 27, true);
    oledStartFrame();

    g_appState = APP_MENU;
    g_menuSelection = 0;
    g_menuDirty = true;
}

void uiTask(void *arg) {
    (void)arg;
    for (;;) {
        statusLedTask();
        buzzerTask();

        switch (g_appState) {
            case APP_MENU:
                menuTask();
                break;
            case APP_LFR:
                if (lfrTask()) {
                    controlStop();
                    statusLedOff();
                    g_appState = APP_MENU;
                    g_menuDirty = true;
                    logPrintf("LFR RETURN TO MENU\n");
                }
                break;
            case APP_LMS:
                if (lmsTask()) {
                    controlStop();
                    statusLedOff();
                    g_appState = APP_MENU;
                    g_menuDirty = true;
                    logPrintf("LMS RETURN TO MENU\n");
                }
                break;
        }

        oledTask();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
