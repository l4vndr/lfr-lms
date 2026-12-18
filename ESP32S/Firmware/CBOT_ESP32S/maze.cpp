#include "maze.h"

#include <stdlib.h>

#include "log.h"

static char g_exploredPath[MAZE_MAX_PATH_LENGTH];
static uint8_t g_exploredLen = 0U;
static char g_shortestPath[MAZE_MAX_PATH_LENGTH];
static uint8_t g_shortestLen = 0U;

int mazeCountActive(const sensor_snapshot_t *snap, uint8_t start,
                    uint8_t end) {
    int count = 0;
    if (snap == NULL || start > end || end >= SENSOR_COUNT) return 0;
    for (uint8_t i = start; i <= end; i++) {
        if (snap->active_mask & (uint16_t)(1U << i)) count++;
    }
    return count;
}

bool mazeCenterOnLine(const sensor_snapshot_t *snap) {
    if (snap == NULL) return false;
    return (snap->active_mask & (uint16_t)(1U << MAZE_CENTER_LEFT)) != 0U ||
           (snap->active_mask & (uint16_t)(1U << MAZE_CENTER_RIGHT)) != 0U;
}

bool mazeLeftBranchDetected(const sensor_snapshot_t *snap) {
    return mazeCountActive(snap, MAZE_LEFT_START, MAZE_LEFT_END) >= 2;
}

bool mazeRightBranchDetected(const sensor_snapshot_t *snap) {
    return mazeCountActive(snap, MAZE_RIGHT_START, MAZE_RIGHT_END) >= 2;
}

bool mazeStraightDetected(const sensor_snapshot_t *snap) {
    return mazeCountActive(snap, MAZE_STRAIGHT_START, MAZE_STRAIGHT_END) >= 1;
}

bool mazeWideSurfaceDetected(const sensor_snapshot_t *snap) {
    return mazeCountActive(snap, 0U, (uint8_t)(SENSOR_COUNT - 1U)) >=
           (int)MAZE_END_MIN_ACTIVE_SENSORS;
}

maze_case_t mazeDetectCase(const sensor_snapshot_t *snap) {
    if (snap == NULL || snap->active_mask == 0U) return MAZE_CASE_DEAD_END;

    bool left = mazeLeftBranchDetected(snap);
    bool right = mazeRightBranchDetected(snap);
    bool straight = mazeStraightDetected(snap);

    if (left && right) return MAZE_CASE_CROSS_JUNCTION;
    if ((left || right) && straight) return MAZE_CASE_T_JUNCTION;
    if (left) return MAZE_CASE_LEFT_TURN;
    if (right) return MAZE_CASE_RIGHT_TURN;
    return MAZE_CASE_STRAIGHT;
}

bool mazeIsJunction(maze_case_t c) {
    return c == MAZE_CASE_LEFT_TURN || c == MAZE_CASE_RIGHT_TURN ||
           c == MAZE_CASE_T_JUNCTION || c == MAZE_CASE_CROSS_JUNCTION;
}

uint16_t mazeMask(const sensor_snapshot_t *snap) {
    return (snap == NULL) ? 0U : snap->active_mask;
}

uint8_t mazeCountMaskChanges(uint16_t a, uint16_t b) {
    uint16_t difference = (uint16_t)(a ^ b);
    uint8_t count = 0U;
    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        if (difference & (uint16_t)(1U << i)) count++;
    }
    return count;
}

int mazeProbeAverageDiff(const int16_t before[SENSOR_COUNT],
                         const sensor_snapshot_t *after) {
    if (before == NULL || after == NULL) return 0;
    long total = 0;
    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        total += abs((int)after->value[i] - (int)before[i]);
    }
    return (int)(total / (long)SENSOR_COUNT);
}

void mazeResetPaths(void) {
    g_exploredLen = 0U;
    g_shortestLen = 0U;
}

bool mazeRecordMove(char token) {
    if (g_exploredLen >= MAZE_MAX_PATH_LENGTH) return false;
    g_exploredPath[g_exploredLen++] = token;
    logPrintf("RECORDED: %c\n", token);
    return true;
}

uint8_t mazeExploredLength(void) { return g_exploredLen; }
uint8_t mazeShortestLength(void) { return g_shortestLen; }

bool mazeShortestGet(uint8_t index, char *token) {
    if (index >= g_shortestLen) return false;
    if (token != NULL) *token = g_shortestPath[index];
    return true;
}

static int mazeTokenAngle(char token) {
    switch (token) {
        case 'L': return 90;
        case 'R': return -90;
        case 'S': return 0;
        case 'B': return 180;
        default: return 0;
    }
}

static char mazeAngleToken(int angle) {
    while (angle > 180) angle -= 360;
    while (angle < -180) angle += 360;
    if (angle == 90) return 'L';
    if (angle == -90) return 'R';
    if (angle == 0) return 'S';
    return 'B';
}

void mazePrintExplorationPath(void) {
    logPrintf("\nEXPLORATION ROUTE\n");
    for (uint8_t i = 0; i < g_exploredLen; i++) {
        logPrintf("%c ", g_exploredPath[i]);
    }
    logPrintf("\nTOTAL DECISIONS: %u\n", (unsigned)g_exploredLen);
}

void mazePrintOptimizedPath(void) {
    for (uint8_t i = 0; i < g_shortestLen; i++) {
        logPrintf("%c ", g_shortestPath[i]);
    }
    logPrintf("\nTOTAL DECISIONS: %u\n", (unsigned)g_shortestLen);
}

void mazeSimplifyPath(void) {
    g_shortestLen = 0U;
    for (uint8_t i = 0; i < g_exploredLen; i++) {
        g_shortestPath[g_shortestLen++] = g_exploredPath[i];
        while (g_shortestLen >= 3U &&
               g_shortestPath[g_shortestLen - 2U] == 'B') {
            int a = mazeTokenAngle(g_shortestPath[g_shortestLen - 3U]);
            int c = mazeTokenAngle(g_shortestPath[g_shortestLen - 1U]);
            char replacement = mazeAngleToken(a + 180 + c);
            g_shortestPath[g_shortestLen - 3U] = replacement;
            g_shortestLen = (uint8_t)(g_shortestLen - 2U);
            logPrintf("REDUCED: %c\n", replacement);
        }
    }
    logPrintf("\n==============================\n");
    logPrintf("OPTIMIZED ROUTE\n");
    logPrintf("==============================\n");
    mazePrintOptimizedPath();
}
