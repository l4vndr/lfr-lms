#include "maze.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * Pure maze-solver logic:
 *   - 16-sensor zone detection and junction classification
 *   - route recording (L, S, R, B) with fixed storage
 *   - angle-based route simplification
 *
 * Timing, motor control, probing, turning, and UI live in maze_run.c.
 */

static char explored_path[MAZE_MAX_PATH_LENGTH];
static uint8_t explored_len = 0U;

static char shortest_path[MAZE_MAX_PATH_LENGTH];
static uint8_t shortest_len = 0U;

/* ------------------------------------------------------------------------- */
/* Sensor zones and classification                                           */
/* ------------------------------------------------------------------------- */

int maze_count_active(const sensor_snapshot_t *snap, uint8_t start,
                      uint8_t end) {
    int count = 0;

    if (snap == 0 || start > end || end >= SENSOR_COUNT) {
        return 0;
    }

    for (uint8_t i = start; i <= end; i++) {
        if (snap->active_mask & (uint16_t)(1U << i)) {
            count++;
        }
    }

    return count;
}

bool maze_center_on_line(const sensor_snapshot_t *snap) {
    if (snap == 0) {
        return false;
    }

    return (snap->active_mask & (uint16_t)(1U << MAZE_CENTER_LEFT)) != 0U ||
           (snap->active_mask & (uint16_t)(1U << MAZE_CENTER_RIGHT)) != 0U;
}

bool maze_left_branch_detected(const sensor_snapshot_t *snap) {
    return maze_count_active(snap, MAZE_LEFT_START, MAZE_LEFT_END) >= 2;
}

bool maze_right_branch_detected(const sensor_snapshot_t *snap) {
    return maze_count_active(snap, MAZE_RIGHT_START, MAZE_RIGHT_END) >= 2;
}

bool maze_straight_detected(const sensor_snapshot_t *snap) {
    return maze_count_active(snap, MAZE_STRAIGHT_START, MAZE_STRAIGHT_END) >= 1;
}

bool maze_wide_surface_detected(const sensor_snapshot_t *snap) {
    return maze_count_active(snap, 0U, (uint8_t)(SENSOR_COUNT - 1U)) >=
           (int)MAZE_END_MIN_ACTIVE_SENSORS;
}

maze_case_t maze_detect_case(const sensor_snapshot_t *snap) {
    if (snap == 0 || snap->active_mask == 0U) {
        return MAZE_CASE_DEAD_END;
    }

    bool left = maze_left_branch_detected(snap);
    bool right = maze_right_branch_detected(snap);
    bool straight = maze_straight_detected(snap);

    if (left && right) {
        return MAZE_CASE_CROSS_JUNCTION;
    }
    if ((left || right) && straight) {
        return MAZE_CASE_T_JUNCTION;
    }
    if (left) {
        return MAZE_CASE_LEFT_TURN;
    }
    if (right) {
        return MAZE_CASE_RIGHT_TURN;
    }

    return MAZE_CASE_STRAIGHT;
}

bool maze_is_junction(maze_case_t c) {
    return c == MAZE_CASE_LEFT_TURN || c == MAZE_CASE_RIGHT_TURN ||
           c == MAZE_CASE_T_JUNCTION || c == MAZE_CASE_CROSS_JUNCTION;
}

/* ------------------------------------------------------------------------- */
/* Probe comparison helpers                                                  */
/* ------------------------------------------------------------------------- */

uint16_t maze_mask(const sensor_snapshot_t *snap) {
    return (snap == 0) ? 0U : snap->active_mask;
}

uint8_t maze_count_mask_changes(uint16_t a, uint16_t b) {
    uint16_t difference = (uint16_t)(a ^ b);
    uint8_t count = 0U;

    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        if (difference & (uint16_t)(1U << i)) {
            count++;
        }
    }

    return count;
}

int maze_probe_average_diff(const int16_t before[SENSOR_COUNT],
                            const sensor_snapshot_t *after) {
    if (before == 0 || after == 0) {
        return 0;
    }

    long total = 0;

    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        total += abs((int)after->value[i] - (int)before[i]);
    }

    return (int)(total / (long)SENSOR_COUNT);
}

/* ------------------------------------------------------------------------- */
/* Route recording                                                           */
/* ------------------------------------------------------------------------- */

void maze_reset_paths(void) {
    explored_len = 0U;
    shortest_len = 0U;
}

bool maze_record_move(char token) {
    if (explored_len >= MAZE_MAX_PATH_LENGTH) {
        return false;
    }

    explored_path[explored_len++] = token;
    printf("RECORDED: %c\n", token);
    return true;
}

uint8_t maze_explored_length(void) {
    return explored_len;
}

uint8_t maze_shortest_length(void) {
    return shortest_len;
}

bool maze_shortest_get(uint8_t index, char *token) {
    if (index >= shortest_len) {
        return false;
    }

    if (token != 0) {
        *token = shortest_path[index];
    }
    return true;
}

/* ------------------------------------------------------------------------- */
/* Route simplification                                                      */
/* ------------------------------------------------------------------------- */

static int token_angle(char token) {
    switch (token) {
    case 'L':
        return 90;
    case 'R':
        return -90;
    case 'S':
        return 0;
    case 'B':
        return 180;
    default:
        return 0;
    }
}

static char angle_token(int angle) {
    while (angle > 180) {
        angle -= 360;
    }
    while (angle < -180) {
        angle += 360;
    }

    if (angle == 90) {
        return 'L';
    }
    if (angle == -90) {
        return 'R';
    }
    if (angle == 0) {
        return 'S';
    }
    return 'B';
}

/* Reduce X-B-Y into one equivalent turn, repeating until stable. */
void maze_simplify_path(void) {
    shortest_len = 0U;

    for (uint8_t i = 0; i < explored_len; i++) {
        shortest_path[shortest_len++] = explored_path[i];

        while (shortest_len >= 3U &&
               shortest_path[shortest_len - 2U] == 'B') {
            int a = token_angle(shortest_path[shortest_len - 3U]);
            int c = token_angle(shortest_path[shortest_len - 1U]);
            char replacement = angle_token(a + 180 + c);

            shortest_path[shortest_len - 3U] = replacement;
            shortest_len = (uint8_t)(shortest_len - 2U);

            printf("REDUCED: %c\n", replacement);
        }
    }

    printf("\n==============================\n");
    printf("OPTIMIZED ROUTE\n");
    printf("==============================\n");
    maze_print_optimized_path();
}

void maze_print_exploration_path(void) {
    printf("\nEXPLORATION ROUTE\n");

    for (uint8_t i = 0; i < explored_len; i++) {
        printf("%c ", explored_path[i]);
    }

    printf("\nTOTAL DECISIONS: %u\n", (unsigned)explored_len);
}

void maze_print_optimized_path(void) {
    for (uint8_t i = 0; i < shortest_len; i++) {
        printf("%c ", shortest_path[i]);
    }

    printf("\nTOTAL DECISIONS: %u\n", (unsigned)shortest_len);
}
