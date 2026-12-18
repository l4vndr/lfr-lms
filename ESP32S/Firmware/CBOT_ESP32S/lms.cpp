#include "lms.h"

#include <stdio.h>

#include "buttons.h"
#include "config.h"
#include "control.h"
#include "log.h"
#include "maze.h"
#include "sensor.h"
#include "status_led.h"
#include "ui.h"

typedef enum {
    LMS_STATE_WAIT_CALIBRATE = 0,
    LMS_STATE_CALIBRATING,
    LMS_STATE_WAIT_START,
    LMS_STATE_FOLLOW,
    LMS_STATE_PROBE_START,
    LMS_STATE_PROBE_RUN,
    LMS_STATE_PROBE_SETTLE,
    LMS_STATE_DECIDE_EXPLORE,
    LMS_STATE_DECIDE_SOLVE,
    LMS_STATE_TURN_BLIND,
    LMS_STATE_TURN_SEEK,
    LMS_STATE_TURN_SETTLE,
    LMS_STATE_WAIT_TO_SOLVE,
    LMS_STATE_FINISHED,
    LMS_STATE_ERROR
} lms_state_t;

typedef enum {
    LMS_PHASE_EXPLORE = 0,
    LMS_PHASE_SOLVE
} lms_phase_t;

static volatile lms_state_t g_lmsState = LMS_STATE_WAIT_CALIBRATE;
static lms_phase_t g_lmsPhase = LMS_PHASE_EXPLORE;

static uint32_t g_lastJunctionMs = 0;
static uint32_t g_lineLostMs = 0;
static bool g_lineLostTracking = false;
static bool g_junctionLatched = false;
static uint8_t g_solveIndex = 0;

static bool g_probeLeftSeen = false;
static bool g_probeRightSeen = false;
static bool g_probeStraightSeen = false;
static int16_t g_probeBefore[SENSOR_COUNT];
static uint16_t g_probeBeforeMask = 0;
static uint32_t g_probeStartMs = 0;
static uint32_t g_probeSettleStartMs = 0;

static bool g_turnLeft = false;
static bool g_turnCenterWasLost = false;
static uint32_t g_turnStartMs = 0;
static uint32_t g_turnBlindEndMs = 0;
static uint32_t g_turnSettleStartMs = 0;

static bool g_lmsScreenDirty = true;
static char g_lmsErrorLine[18];

static void lmsShowScreen(const char *line1, const char *line2) {
    if (uiIsBusy()) return;
    if (uiMessageLines(line1, line2)) g_lmsScreenDirty = false;
}

static void lmsRefreshScreen(void) {
    if (!g_lmsScreenDirty) return;

    switch (g_lmsState) {
        case LMS_STATE_WAIT_CALIBRATE:
            lmsShowScreen("LMS MODE", "BTN1: Calibrate");
            break;
        case LMS_STATE_CALIBRATING:
            lmsShowScreen("Calibrating...", "Keep on track");
            break;
        case LMS_STATE_WAIT_START:
            lmsShowScreen("BTN2: Explore", "BTN1: Recal");
            break;
        case LMS_STATE_WAIT_TO_SOLVE:
            lmsShowScreen("Place at start", "BTN2: Solve");
            break;
        case LMS_STATE_FINISHED:
            lmsShowScreen("MAZE SOLVED", "BTN2: Menu");
            break;
        case LMS_STATE_ERROR:
            lmsShowScreen("LMS ERROR", g_lmsErrorLine);
            break;
        default:
            if (g_lmsPhase == LMS_PHASE_EXPLORE) {
                lmsShowScreen("Exploring...", "BTN1: STOP");
            } else {
                lmsShowScreen("Solving...", "BTN1: STOP");
            }
            break;
    }
}

static void lmsEnterError(const char *logMessage, const char *uiMessage) {
    controlStop();
    statusLedBlinkStart(10U, 100U, 100U, true);
    logPrintf("SOLVER ERROR: %s\n", logMessage);
    snprintf(g_lmsErrorLine, sizeof(g_lmsErrorLine), "%s", uiMessage);
    g_lmsState = LMS_STATE_ERROR;
    g_lmsScreenDirty = true;
}

static void lmsFinishExploration(void) {
    controlStop();
    g_lmsState = LMS_STATE_WAIT_TO_SOLVE;
    g_lmsScreenDirty = true;

    logPrintf("\n================================\n");
    logPrintf("       EXPLORATION COMPLETE\n");
    logPrintf("================================\n");
    mazePrintExplorationPath();
    mazeSimplifyPath();
    logPrintf("\nPLACE BOT AT ORIGINAL START\n");
    logPrintf("KEEP SAME ORIENTATION\n");
    logPrintf("PRESS BTN2 TO SOLVE\n");

    statusLedBlinkStart(3U, 250U, 250U, true);
}

static void lmsFinishSolve(void) {
    controlStop();
    g_lmsState = LMS_STATE_FINISHED;
    g_lmsScreenDirty = true;
    logPrintf("\n================================\n");
    logPrintf("          MAZE SOLVED\n");
    logPrintf("================================\n");
    statusLedBlinkStart(5U, 250U, 250U, true);
}

static void lmsCompleteStep(void) {
    g_lastJunctionMs = millis();
    g_lineLostTracking = false;
    g_lineLostMs = 0;
    g_junctionLatched = true;
    statusLedOff();
    if (g_lmsPhase == LMS_PHASE_EXPLORE) {
        logPrintf("EXPLORATION STEP COMPLETE\n");
    }
    controlMazeResume();
    g_lmsState = LMS_STATE_FOLLOW;
    g_lmsScreenDirty = true;
}

static void lmsStartTurnAction(char action) {
    logPrintf("EXECUTING: %c\n", action);

    if (action == 'S') {
        controlStop();
        controlMazeResetPid();
        lmsCompleteStep();
        return;
    }
    if (action != 'L' && action != 'R' && action != 'B') {
        lmsEnterError("INVALID ROUTE TOKEN", "BAD ROUTE");
        return;
    }

    g_turnLeft = (action == 'L');
    g_turnCenterWasLost = false;
    g_turnStartMs = millis();
    g_turnBlindEndMs = g_turnStartMs + MAZE_BLIND_SPIN_MS;

    if (g_turnLeft) {
        controlSetOpenLoop(-MAZE_TURN_SPEED, MAZE_TURN_SPEED);
    } else {
        controlSetOpenLoop(MAZE_TURN_SPEED, -MAZE_TURN_SPEED);
    }
    g_lmsState = LMS_STATE_TURN_BLIND;
    g_lmsScreenDirty = true;
}

static void lmsBeginProbe(const sensor_snapshot_t *snap) {
    g_probeLeftSeen = mazeLeftBranchDetected(snap);
    g_probeRightSeen = mazeRightBranchDetected(snap);
    g_probeStraightSeen = mazeStraightDetected(snap);
    g_lmsState = LMS_STATE_PROBE_START;
    g_lmsScreenDirty = true;
}

static void lmsHandleExploreNode(maze_case_t c, const sensor_snapshot_t *snap) {
    controlStop();
    statusLedOn();
    g_lmsScreenDirty = true;

    if (c == MAZE_CASE_DEAD_END) {
        logPrintf("DEAD END\n");
        if (!mazeRecordMove('B')) {
            lmsEnterError("PATH MEMORY FULL", "PATH FULL");
            return;
        }
        lmsStartTurnAction('B');
        return;
    }
    lmsBeginProbe(snap);
}

static void lmsHandleSolveNode(maze_case_t c, const sensor_snapshot_t *snap) {
    controlStop();
    g_lmsScreenDirty = true;

    if (c == MAZE_CASE_DEAD_END) {
        char next = 0;
        if (mazeShortestGet(g_solveIndex, &next) && next == 'B') {
            g_solveIndex++;
            logPrintf("SOLVE: U-TURN\n");
            lmsStartTurnAction(next);
            return;
        }
        lmsEnterError("UNEXPECTED DEAD END", "BAD DEAD END");
        return;
    }
    lmsBeginProbe(snap);
}

static void lmsStartExploration(void) {
    mazeResetPaths();
    g_solveIndex = 0U;
    g_lastJunctionMs = millis();
    g_lineLostTracking = false;
    g_lineLostMs = 0;
    g_junctionLatched = false;
    g_lmsPhase = LMS_PHASE_EXPLORE;

    controlMazeStart(MAZE_START_SPEED, MAZE_LINE_SPEED, MAZE_KP_DEFAULT,
                     MAZE_KI_DEFAULT, MAZE_KD_DEFAULT);
    statusLedOff();
    logPrintf("\nEXPLORATION STARTED\n");
    g_lmsState = LMS_STATE_FOLLOW;
    g_lmsScreenDirty = true;
}

static void lmsStartSolve(void) {
    g_solveIndex = 0U;
    g_lastJunctionMs = millis();
    g_lineLostTracking = false;
    g_lineLostMs = 0;
    g_junctionLatched = false;
    g_lmsPhase = LMS_PHASE_SOLVE;

    controlMazeStart(MAZE_START_SPEED, MAZE_LINE_SPEED, MAZE_KP_DEFAULT,
                     MAZE_KI_DEFAULT, MAZE_KD_DEFAULT);
    statusLedOff();
    logPrintf("\nSHORTEST PATH SOLVING STARTED\n");
    g_lmsState = LMS_STATE_FOLLOW;
    g_lmsScreenDirty = true;
}

static void lmsFollowStep(void) {
    sensor_snapshot_t snap;
    sensorGetSnapshot(&snap);

    maze_case_t c = mazeDetectCase(&snap);
    uint32_t now = millis();
    bool junction =
        mazeIsJunction(c) || mazeWideSurfaceDetected(&snap);

    if (junction) {
        g_lineLostTracking = false;
        if (!g_junctionLatched &&
            (uint32_t)(now - g_lastJunctionMs) > MAZE_JUNCTION_COOLDOWN_MS) {
            g_junctionLatched = true;
            if (g_lmsPhase == LMS_PHASE_EXPLORE) {
                lmsHandleExploreNode(c, &snap);
            } else {
                lmsHandleSolveNode(c, &snap);
            }
        }
        return;
    }

    if (c != MAZE_CASE_DEAD_END) g_junctionLatched = false;

    if (c == MAZE_CASE_DEAD_END) {
        if (!g_lineLostTracking) {
            g_lineLostTracking = true;
            g_lineLostMs = now;
        }
        if (!g_junctionLatched &&
            (uint32_t)(now - g_lineLostMs) >= MAZE_DEAD_END_CONFIRM_MS &&
            (uint32_t)(now - g_lastJunctionMs) > MAZE_JUNCTION_COOLDOWN_MS) {
            g_junctionLatched = true;
            g_lineLostTracking = false;
            g_lineLostMs = 0;
            if (g_lmsPhase == LMS_PHASE_EXPLORE) {
                lmsHandleExploreNode(MAZE_CASE_DEAD_END, &snap);
            } else {
                lmsHandleSolveNode(MAZE_CASE_DEAD_END, &snap);
            }
        }
        return;
    }

    g_lineLostTracking = false;
    g_lineLostMs = 0;
}

static void lmsProbeStart(void) {
    sensor_snapshot_t snap;
    sensorGetSnapshot(&snap);

    g_probeLeftSeen |= mazeLeftBranchDetected(&snap);
    g_probeRightSeen |= mazeRightBranchDetected(&snap);
    g_probeStraightSeen |= mazeStraightDetected(&snap);

    g_probeBeforeMask = mazeMask(&snap);
    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        g_probeBefore[i] = snap.value[i];
    }

    controlSetOpenLoop(MAZE_INCH_SPEED, MAZE_INCH_SPEED);
    g_probeStartMs = millis();
    g_lmsState = LMS_STATE_PROBE_RUN;
}

static void lmsProbeRun(void) {
    sensor_snapshot_t snap;
    sensorGetSnapshot(&snap);

    if (mazeLeftBranchDetected(&snap)) g_probeLeftSeen = true;
    if (mazeRightBranchDetected(&snap)) g_probeRightSeen = true;
    if (mazeStraightDetected(&snap)) g_probeStraightSeen = true;

    uint32_t now = millis();
    if ((uint32_t)(now - g_probeStartMs) >= MAZE_END_PROBE_MS) {
        controlStop();
        g_probeSettleStartMs = now;
        g_lmsState = LMS_STATE_PROBE_SETTLE;
    }
}

static void lmsProbeSettle(void) {
    uint32_t now = millis();
    if ((uint32_t)(now - g_probeSettleStartMs) < MAZE_END_SETTLE_MS) return;

    sensor_snapshot_t snap;
    sensorGetSnapshot(&snap);

    int averageDiff = mazeProbeAverageDiff(g_probeBefore, &snap);
    uint8_t maskChanges =
        mazeCountMaskChanges(g_probeBeforeMask, mazeMask(&snap));
    bool broad = mazeWideSurfaceDetected(&snap);

    logPrintf("END DIFF: %d MASK CHANGE: %u BROAD: %d\n", averageDiff,
              (unsigned)maskChanges, broad ? 1 : 0);

    bool stable = (averageDiff <= MAZE_END_AVG_DIFF) &&
                  (maskChanges <= MAZE_END_MAX_MASK_CHANGES);
    bool endpoint = stable && broad;

    if (endpoint) {
        if (g_lmsPhase == LMS_PHASE_EXPLORE) {
            lmsFinishExploration();
        } else {
            lmsFinishSolve();
        }
        return;
    }

    g_lmsState = (g_lmsPhase == LMS_PHASE_EXPLORE)
                     ? LMS_STATE_DECIDE_EXPLORE
                     : LMS_STATE_DECIDE_SOLVE;
}

static void lmsDecideExplore(void) {
    char action = 'S';
    if (g_probeLeftSeen) {
        action = 'L';
    } else if (g_probeStraightSeen) {
        action = 'S';
    } else if (g_probeRightSeen) {
        action = 'R';
    } else {
        action = 'B';
    }

    if (!mazeRecordMove(action)) {
        lmsEnterError("PATH MEMORY FULL", "PATH FULL");
        return;
    }
    lmsStartTurnAction(action);
}

static void lmsDecideSolve(void) {
    char action = 0;
    if (g_solveIndex >= mazeShortestLength() ||
        !mazeShortestGet(g_solveIndex, &action)) {
        lmsEnterError("ROUTE EXHAUSTED", "ROUTE EXHAUSTED");
        return;
    }
    g_solveIndex++;
    logPrintf("SOLVE STEP %u: %c\n", (unsigned)g_solveIndex, action);
    lmsStartTurnAction(action);
}

static void lmsTurnStep(void) {
    uint32_t now = millis();
    switch (g_lmsState) {
        case LMS_STATE_TURN_BLIND:
            if ((int32_t)(now - g_turnBlindEndMs) < 0) return;
            g_lmsState = LMS_STATE_TURN_SEEK;
            return;

        case LMS_STATE_TURN_SEEK: {
            if ((uint32_t)(now - g_turnStartMs) >= MAZE_TURN_TIMEOUT_MS) {
                controlStop();
                logPrintf("TURN TIMEOUT\n");
                lmsEnterError(
                    g_lmsPhase == LMS_PHASE_EXPLORE
                        ? "EXPLORATION TURN FAILED"
                        : "SOLVE TURN FAILED",
                    "TURN FAILED");
                return;
            }

            sensor_snapshot_t snap;
            sensorGetSnapshot(&snap);
            bool center = mazeCenterOnLine(&snap);
            if (!center) g_turnCenterWasLost = true;
            if (g_turnCenterWasLost && center) {
                controlStop();
                g_turnSettleStartMs = now;
                g_lmsState = LMS_STATE_TURN_SETTLE;
            }
            return;
        }

        case LMS_STATE_TURN_SETTLE:
            if ((uint32_t)(now - g_turnSettleStartMs) < MAZE_TURN_SETTLE_MS) {
                return;
            }
            controlMazeResetPid();
            lmsCompleteStep();
            return;

        default:
            return;
    }
}

static bool lmsIsActiveState(void) {
    return g_lmsState == LMS_STATE_FOLLOW ||
           g_lmsState == LMS_STATE_PROBE_START ||
           g_lmsState == LMS_STATE_PROBE_RUN ||
           g_lmsState == LMS_STATE_PROBE_SETTLE ||
           g_lmsState == LMS_STATE_DECIDE_EXPLORE ||
           g_lmsState == LMS_STATE_DECIDE_SOLVE ||
           g_lmsState == LMS_STATE_TURN_BLIND ||
           g_lmsState == LMS_STATE_TURN_SEEK ||
           g_lmsState == LMS_STATE_TURN_SETTLE ||
           g_lmsState == LMS_STATE_WAIT_TO_SOLVE;
}

void lmsInit(void) {
    controlStop();
    mazeResetPaths();

    g_lmsState = LMS_STATE_WAIT_CALIBRATE;
    g_lmsPhase = LMS_PHASE_EXPLORE;
    g_lastJunctionMs = 0;
    g_lineLostMs = 0;
    g_lineLostTracking = false;
    g_junctionLatched = false;
    g_solveIndex = 0;

    g_probeLeftSeen = false;
    g_probeRightSeen = false;
    g_probeStraightSeen = false;
    g_probeBeforeMask = 0;

    g_turnLeft = false;
    g_turnCenterWasLost = false;
    g_turnStartMs = 0;
    g_turnBlindEndMs = 0;
    g_turnSettleStartMs = 0;

    g_lmsErrorLine[0] = '\0';
    g_lmsScreenDirty = true;

    statusLedOff();
    logPrintf("\nLMS MODE\nPRESS BTN1 TO CALIBRATE\n");
}

bool lmsTask(void) {
    uint8_t ev = buttonsTakeEvents();

    if ((ev & BTN_EVT_BTN1_PRESS) && lmsIsActiveState()) {
        lmsEnterError("EMERGENCY STOP", "EMERGENCY STOP");
        lmsRefreshScreen();
        return false;
    }

    switch (g_lmsState) {
        case LMS_STATE_WAIT_CALIBRATE:
            if (ev & BTN_EVT_BTN1_PRESS) {
                logPrintf("CALIBRATION START\n");
                statusLedOn();
                controlStartCalibration();
                g_lmsState = LMS_STATE_CALIBRATING;
                g_lmsScreenDirty = true;
            }
            break;

        case LMS_STATE_CALIBRATING:
            if (controlCalibrationDone()) {
                statusLedOff();
                sensorLogCalibration();
                logPrintf("CALIBRATION COMPLETE\n");
                g_lmsState = LMS_STATE_WAIT_START;
                g_lmsScreenDirty = true;
            }
            break;

        case LMS_STATE_WAIT_START:
            if (ev & BTN_EVT_BTN1_PRESS) {
                logPrintf("CALIBRATION START\n");
                statusLedOn();
                controlStartCalibration();
                g_lmsState = LMS_STATE_CALIBRATING;
                g_lmsScreenDirty = true;
            } else if (ev & BTN_EVT_BTN2_PRESS) {
                lmsStartExploration();
            }
            break;

        case LMS_STATE_FOLLOW:
            lmsFollowStep();
            break;
        case LMS_STATE_PROBE_START:
            lmsProbeStart();
            break;
        case LMS_STATE_PROBE_RUN:
            lmsProbeRun();
            break;
        case LMS_STATE_PROBE_SETTLE:
            lmsProbeSettle();
            break;
        case LMS_STATE_DECIDE_EXPLORE:
            lmsDecideExplore();
            break;
        case LMS_STATE_DECIDE_SOLVE:
            lmsDecideSolve();
            break;
        case LMS_STATE_TURN_BLIND:
        case LMS_STATE_TURN_SEEK:
        case LMS_STATE_TURN_SETTLE:
            lmsTurnStep();
            break;

        case LMS_STATE_WAIT_TO_SOLVE:
            if (ev & BTN_EVT_BTN2_PRESS) lmsStartSolve();
            break;

        case LMS_STATE_FINISHED:
        case LMS_STATE_ERROR:
            lmsRefreshScreen();
            if (ev & BTN_EVT_BTN2_PRESS) {
                statusLedOff();
                logPrintf("LMS RETURN TO MENU\n");
                return true;
            }
            return false;

        default:
            g_lmsState = LMS_STATE_ERROR;
            g_lmsScreenDirty = true;
            break;
    }

    lmsRefreshScreen();
    return false;
}

int lmsGetState(void) { return (int)g_lmsState; }
