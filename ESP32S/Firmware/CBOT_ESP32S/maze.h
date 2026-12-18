#pragma once

#include <Arduino.h>
#include "config.h"
#include "sensor.h"

typedef enum {
    MAZE_CASE_STRAIGHT = 0,
    MAZE_CASE_LEFT_TURN,
    MAZE_CASE_RIGHT_TURN,
    MAZE_CASE_T_JUNCTION,
    MAZE_CASE_CROSS_JUNCTION,
    MAZE_CASE_DEAD_END
} maze_case_t;

/* Maze feature detection from a sensor snapshot. */
int mazeCountActive(const sensor_snapshot_t *snap, uint8_t start, uint8_t end);
bool mazeCenterOnLine(const sensor_snapshot_t *snap);
bool mazeLeftBranchDetected(const sensor_snapshot_t *snap);
bool mazeRightBranchDetected(const sensor_snapshot_t *snap);
bool mazeStraightDetected(const sensor_snapshot_t *snap);
bool mazeWideSurfaceDetected(const sensor_snapshot_t *snap);
maze_case_t mazeDetectCase(const sensor_snapshot_t *snap);
bool mazeIsJunction(maze_case_t c);
uint16_t mazeMask(const sensor_snapshot_t *snap);
uint8_t mazeCountMaskChanges(uint16_t a, uint16_t b);
int mazeProbeAverageDiff(const int16_t before[SENSOR_COUNT],
                         const sensor_snapshot_t *after);

/* Exploration path recording and shortest-route simplification. */
void mazeResetPaths(void);
bool mazeRecordMove(char token);
uint8_t mazeExploredLength(void);
uint8_t mazeShortestLength(void);
bool mazeShortestGet(uint8_t index, char *token);
void mazePrintExplorationPath(void);
void mazePrintOptimizedPath(void);
void mazeSimplifyPath(void);
