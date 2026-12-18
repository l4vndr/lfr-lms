#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sensor.h"

/* ========================================================================= */
/* LMS maze solver constants                                                 */
/* ========================================================================= */

#define MAZE_MAX_PATH_LENGTH       120U

#define MAZE_TURN_SPEED            100
#define MAZE_INCH_SPEED            80

#define MAZE_TURN_TIMEOUT_MS       3000U
#define MAZE_BLIND_SPIN_MS         120U
#define MAZE_TURN_SETTLE_MS        50U
#define MAZE_JUNCTION_COOLDOWN_MS  300U
#define MAZE_DEAD_END_CONFIRM_MS   120U

#define MAZE_END_PROBE_MS          80U
#define MAZE_END_SETTLE_MS         20U
#define MAZE_END_AVG_DIFF          70
#define MAZE_END_MAX_MASK_CHANGES  2U
#define MAZE_END_MIN_ACTIVE_SENSORS 10U

/* Sensor zones: 0-3 left, 4-11 straight, 12-15 right. */
#define MAZE_CENTER_LEFT           7U
#define MAZE_CENTER_RIGHT          8U
#define MAZE_LEFT_START            0U
#define MAZE_LEFT_END              3U
#define MAZE_STRAIGHT_START        4U
#define MAZE_STRAIGHT_END          11U
#define MAZE_RIGHT_START           12U
#define MAZE_RIGHT_END             15U

typedef enum {
    MAZE_CASE_STRAIGHT = 0,
    MAZE_CASE_LEFT_TURN,
    MAZE_CASE_RIGHT_TURN,
    MAZE_CASE_T_JUNCTION,
    MAZE_CASE_CROSS_JUNCTION,
    MAZE_CASE_DEAD_END
} maze_case_t;

/* Sensor zone / junction helpers ----------------------------------------- */

int maze_count_active(const sensor_snapshot_t *snap, uint8_t start, uint8_t end);
bool maze_center_on_line(const sensor_snapshot_t *snap);
bool maze_left_branch_detected(const sensor_snapshot_t *snap);
bool maze_right_branch_detected(const sensor_snapshot_t *snap);
bool maze_straight_detected(const sensor_snapshot_t *snap);
bool maze_wide_surface_detected(const sensor_snapshot_t *snap);
maze_case_t maze_detect_case(const sensor_snapshot_t *snap);
bool maze_is_junction(maze_case_t c);

uint16_t maze_mask(const sensor_snapshot_t *snap);
uint8_t maze_count_mask_changes(uint16_t a, uint16_t b);
int maze_probe_average_diff(const int16_t before[SENSOR_COUNT],
                            const sensor_snapshot_t *after);

/* Route storage and simplification --------------------------------------- */

void maze_reset_paths(void);
bool maze_record_move(char token);
void maze_simplify_path(void);
uint8_t maze_explored_length(void);
uint8_t maze_shortest_length(void);
bool maze_shortest_get(uint8_t index, char *token);
void maze_print_exploration_path(void);
void maze_print_optimized_path(void);
