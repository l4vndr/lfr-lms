#include "maze.h"
#include "test_common.h"

#include <string.h>

static sensor_snapshot_t make_snapshot(uint16_t active_mask) {
    sensor_snapshot_t snap;
    memset(&snap, 0, sizeof(snap));
    snap.active_mask = active_mask;
    return snap;
}

static void set_active_values(sensor_snapshot_t *snap, uint16_t mask,
                              int16_t value) {
    snap->active_mask = mask;
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        snap->value[i] = (mask & (uint16_t)(1U << i)) ? value : 0;
    }
}

static uint16_t bits(unsigned first, unsigned count) {
    uint16_t mask = 0;
    for (unsigned i = 0; i < count; i++) {
        mask |= (uint16_t)(1U << (first + i));
    }
    return mask;
}

static void test_zone_counting_and_detection(void) {
    sensor_snapshot_t snap = make_snapshot((uint16_t)((1U << 0) | (1U << 3) |
                                                      (1U << 7) | (1U << 8) |
                                                      (1U << 15)));

    CHECK_INT(maze_count_active(&snap, 0, 3), 2);
    CHECK_INT(maze_count_active(&snap, 4, 11), 2);
    CHECK_INT(maze_count_active(&snap, 12, 15), 1);
    CHECK_INT(maze_count_active(&snap, 3, 3), 1);
    CHECK_INT(maze_count_active(&snap, 0, 15), 5);

    /* Single active sensors and empty zones are counted exactly. */
    snap = make_snapshot((uint16_t)(1U << 0));
    CHECK_INT(maze_count_active(&snap, 0, 3), 1);
    CHECK_INT(maze_count_active(&snap, 1, 3), 0);

    /* Invalid ranges are rejected. */
    CHECK_INT(maze_count_active(0, 0, 3), 0);
    CHECK_INT(maze_count_active(&snap, 4, 2), 0);
    CHECK_INT(maze_count_active(&snap, 0, 16), 0);

    CHECK(maze_center_on_line(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 7)}));
    CHECK(maze_center_on_line(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 8)}));
    CHECK(!maze_center_on_line(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 6)}));
    CHECK(!maze_center_on_line(0));
}

static void test_branch_thresholds(void) {
    /* Left and right need at least two active sensors. */
    CHECK(!maze_left_branch_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 0)}));
    CHECK(maze_left_branch_detected(
        &(sensor_snapshot_t){.active_mask = bits(0, 2)}));
    CHECK(!maze_right_branch_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 15)}));
    CHECK(maze_right_branch_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)((1U << 12) |
                                                       (1U << 15))}));

    /* Straight needs at least one active center-zone sensor. */
    CHECK(!maze_straight_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 3)}));
    CHECK(maze_straight_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 4)}));
    CHECK(maze_straight_detected(
        &(sensor_snapshot_t){.active_mask = (uint16_t)(1U << 11)}));

    /* A broad surface needs at least 10 active sensors. */
    CHECK(!maze_wide_surface_detected(
        &(sensor_snapshot_t){.active_mask = bits(0, 9)}));
    CHECK(maze_wide_surface_detected(
        &(sensor_snapshot_t){.active_mask = bits(0, 10)}));
}

static void test_junction_classification(void) {
    sensor_snapshot_t empty = make_snapshot(0);
    sensor_snapshot_t left = make_snapshot(bits(0, 2));
    sensor_snapshot_t right = make_snapshot(bits(12, 2));
    sensor_snapshot_t straight = make_snapshot(bits(7, 2));
    sensor_snapshot_t t_left = make_snapshot((uint16_t)(bits(0, 2) | (1U << 5)));
    sensor_snapshot_t t_right =
        make_snapshot((uint16_t)(bits(12, 2) | (1U << 5)));
    sensor_snapshot_t cross =
        make_snapshot((uint16_t)(bits(0, 2) | bits(12, 2)));
    sensor_snapshot_t cross_straight =
        make_snapshot((uint16_t)(bits(0, 2) | bits(12, 2) | (1U << 8)));

    CHECK_INT(maze_detect_case(&empty), MAZE_CASE_DEAD_END);
    CHECK_INT(maze_detect_case(0), MAZE_CASE_DEAD_END);
    CHECK_INT(maze_detect_case(&straight), MAZE_CASE_STRAIGHT);
    CHECK_INT(maze_detect_case(&left), MAZE_CASE_LEFT_TURN);
    CHECK_INT(maze_detect_case(&right), MAZE_CASE_RIGHT_TURN);
    CHECK_INT(maze_detect_case(&t_left), MAZE_CASE_T_JUNCTION);
    CHECK_INT(maze_detect_case(&t_right), MAZE_CASE_T_JUNCTION);
    CHECK_INT(maze_detect_case(&cross), MAZE_CASE_CROSS_JUNCTION);
    CHECK_INT(maze_detect_case(&cross_straight), MAZE_CASE_CROSS_JUNCTION);

    CHECK(maze_is_junction(MAZE_CASE_LEFT_TURN));
    CHECK(maze_is_junction(MAZE_CASE_RIGHT_TURN));
    CHECK(maze_is_junction(MAZE_CASE_T_JUNCTION));
    CHECK(maze_is_junction(MAZE_CASE_CROSS_JUNCTION));
    CHECK(!maze_is_junction(MAZE_CASE_STRAIGHT));
    CHECK(!maze_is_junction(MAZE_CASE_DEAD_END));
}

static void test_probe_helpers(void) {
    sensor_snapshot_t snap = make_snapshot((uint16_t)0x00F0);
    CHECK_INT(maze_mask(&snap), 0x00F0);
    CHECK_INT(maze_mask(0), 0);

    CHECK_INT(maze_count_mask_changes(0x0000, 0x0000), 0);
    CHECK_INT(maze_count_mask_changes(0xFFFF, 0xFFFF), 0);
    CHECK_INT(maze_count_mask_changes(0x0000, 0xFFFF), 16);
    CHECK_INT(maze_count_mask_changes(0x5555, 0xAAAA), 16);
    CHECK_INT(maze_count_mask_changes(0x000F, 0x0007), 1);
    CHECK_INT(maze_count_mask_changes(0x00F0, 0x000F), 8);

    int16_t before[SENSOR_COUNT] = {0};
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        before[i] = 500;
    }
    set_active_values(&snap, 0xFFFF, 400);
    CHECK_INT(maze_probe_average_diff(before, &snap), 100);

    set_active_values(&snap, 0, 0);
    snap.value[0] = 100;
    snap.value[1] = 100;
    before[0] = 0;
    before[1] = 0;
    for (unsigned i = 2; i < SENSOR_COUNT; i++) {
        before[i] = 0;
    }
    CHECK_INT(maze_probe_average_diff(before, &snap), 12);

    /* Absolute differences are summed regardless of sign. */
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        before[i] = 100;
        snap.value[i] = 0;
    }
    CHECK_INT(maze_probe_average_diff(before, &snap), 100);
    CHECK_INT(maze_probe_average_diff(0, &snap), 0);
    CHECK_INT(maze_probe_average_diff(before, 0), 0);
}

static void collect_shortest(char *out, size_t out_size) {
    uint8_t len = maze_shortest_length();
    if ((size_t)len + 1U > out_size) {
        out[0] = '\0';
        return;
    }

    for (uint8_t i = 0; i < len; i++) {
        char token = 0;
        CHECK(maze_shortest_get(i, &token));
        out[i] = token;
    }
    out[len] = '\0';
}

static void simplify_string(const char *path, char *out, size_t out_size) {
    maze_reset_paths();
    for (size_t i = 0; path[i] != '\0'; i++) {
        CHECK(maze_record_move(path[i]));
    }
    maze_simplify_path();
    collect_shortest(out, out_size);
}

static void test_route_storage_and_simplification(void) {
    char out[MAZE_MAX_PATH_LENGTH + 1];
    char token = 0;

    maze_reset_paths();
    CHECK_INT(maze_explored_length(), 0);
    CHECK_INT(maze_shortest_length(), 0);
    CHECK(!maze_shortest_get(0, &token));

    CHECK(maze_record_move('L'));
    CHECK(maze_record_move('S'));
    CHECK_INT(maze_explored_length(), 2);
    CHECK_INT(maze_shortest_length(), 0);

    maze_simplify_path();
    CHECK_INT(maze_shortest_length(), 2);
    CHECK(maze_shortest_get(0, &token));
    CHECK_INT(token, 'L');
    CHECK(maze_shortest_get(1, &token));
    CHECK_INT(token, 'S');
    CHECK(!maze_shortest_get(2, &token));

    maze_print_exploration_path();
    maze_print_optimized_path();

    simplify_string("", out, sizeof(out));
    CHECK_STR(out, "");

    simplify_string("L", out, sizeof(out));
    CHECK_STR(out, "L");

    simplify_string("LBL", out, sizeof(out));
    CHECK_STR(out, "S");

    simplify_string("LBS", out, sizeof(out));
    CHECK_STR(out, "R");

    simplify_string("RBL", out, sizeof(out));
    CHECK_STR(out, "B");

    simplify_string("RBR", out, sizeof(out));
    CHECK_STR(out, "S");

    /* Second reduction happens after the first X-B-Y triple collapses. */
    simplify_string("LBLBL", out, sizeof(out));
    CHECK_STR(out, "R");

    simplify_string("LSBL", out, sizeof(out));
    CHECK_STR(out, "LR");

    simplify_string("BB", out, sizeof(out));
    CHECK_STR(out, "BB");

    /* Path memory guard: capacity is 120, the 121st move is rejected. */
    maze_reset_paths();
    for (int i = 0; i < (int)MAZE_MAX_PATH_LENGTH; i++) {
        CHECK(maze_record_move('S'));
    }
    CHECK_INT(maze_explored_length(), MAZE_MAX_PATH_LENGTH);
    CHECK(!maze_record_move('L'));
    CHECK_INT(maze_explored_length(), MAZE_MAX_PATH_LENGTH);
}

int main(void) {
    test_zone_counting_and_detection();
    test_branch_thresholds();
    test_junction_classification();
    test_probe_helpers();
    test_route_storage_and_simplification();
    TEST_SUMMARY();
}
