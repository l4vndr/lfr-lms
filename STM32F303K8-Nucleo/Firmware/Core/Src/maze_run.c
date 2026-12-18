#include "maze_run.h"

#include <stdio.h>
#include <string.h>

#include "buttons.h"
#include "control.h"
#include "maze.h"
#include "sensor.h"
#include "status_led.h"
#include "stm32f3xx_hal.h"
#include "ui.h"

/*
 * Non-blocking state machine for the LMS (line maze solver).
 *
 * Algorithm:
 *   1. Calibrate on BTN1 (control tick spins the robot non-blockingly).
 *   2. Start left-first exploration on BTN2.
 *   3. Record L/S/R/B decisions at junctions and dead ends.
 *   4. Probe for the wide final platform with a short 80 ms forward inch.
 *   5. Simplify the route by reducing X-B-Y triples.
 *   6. Wait for manual repositioning on BTN2, then replay the shortest path.
 *
 * The high-priority 1 kHz control tick runs the maze PID line follower and
 * open-loop turn/probe commands. This task only performs state transitions,
 * sensor snapshots, timing, logging, and UI updates, so it never delays the
 * control loop.
 */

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

static lms_state_t state = LMS_STATE_WAIT_CALIBRATE;
static lms_phase_t phase = LMS_PHASE_EXPLORE;

static uint32_t last_junction_ms = 0;
static uint32_t line_lost_ms = 0;
static bool line_lost_tracking = false;
static bool junction_latched = false;
static uint8_t solve_index = 0;

/* Probe state */
static bool probe_left_seen = false;
static bool probe_right_seen = false;
static bool probe_straight_seen = false;
static int16_t probe_before[SENSOR_COUNT];
static uint16_t probe_before_mask = 0;
static uint32_t probe_start_ms = 0;
static uint32_t probe_settle_start_ms = 0;

/* Turn state */
static bool turn_left = false;
static bool turn_center_was_lost = false;
static uint32_t turn_start_ms = 0;
static uint32_t turn_blind_end_ms = 0;
static uint32_t turn_settle_start_ms = 0;

/* UI state */
static bool screen_dirty = true;
static char error_line[18];

/* ------------------------------------------------------------------------- */
/* UI helpers                                                                */
/* ------------------------------------------------------------------------- */

static void show_screen(const char *line1, const char *line2) {
    if (ui_is_busy()) {
        return;
    }

    ui_message_lines(line1, line2);
    screen_dirty = false;
}

static void refresh_screen(void) {
    if (!screen_dirty) {
        return;
    }

    switch (state) {
    case LMS_STATE_WAIT_CALIBRATE:
        show_screen("LMS MODE", "BTN1: Calibrate");
        break;
    case LMS_STATE_CALIBRATING:
        show_screen("Calibrating...", "Keep on track");
        break;
    case LMS_STATE_WAIT_START:
        show_screen("BTN2: Explore", "BTN1: Recal");
        break;
    case LMS_STATE_WAIT_TO_SOLVE:
        show_screen("Place at start", "BTN2: Solve");
        break;
    case LMS_STATE_FINISHED:
        show_screen("MAZE SOLVED", "BTN2: Menu");
        break;
    case LMS_STATE_ERROR:
        show_screen("LMS ERROR", error_line);
        break;
    default:
        if (phase == LMS_PHASE_EXPLORE) {
            show_screen("Exploring...", "BTN1: STOP");
        } else {
            show_screen("Solving...", "BTN1: STOP");
        }
        break;
    }
}

/* ------------------------------------------------------------------------- */
/* Error / finish helpers                                                    */
/* ------------------------------------------------------------------------- */

static void enter_error(const char *log_message, const char *ui_message) {
    control_stop();
    status_led_blink_start(10U, 100U, 100U, true);

    printf("SOLVER ERROR: %s\n", log_message);
    snprintf(error_line, sizeof(error_line), "%s", ui_message);

    state = LMS_STATE_ERROR;
    screen_dirty = true;
}

static void finish_exploration(void) {
    control_stop();
    state = LMS_STATE_WAIT_TO_SOLVE;
    screen_dirty = true;

    printf("\n================================\n");
    printf("       EXPLORATION COMPLETE\n");
    printf("================================\n");

    maze_print_exploration_path();
    maze_simplify_path();

    printf("\nPLACE BOT AT ORIGINAL START\n");
    printf("KEEP SAME ORIENTATION\n");
    printf("PRESS BTN2 TO SOLVE\n");

    status_led_blink_start(3U, 250U, 250U, true);
}

static void finish_solve(void) {
    control_stop();
    state = LMS_STATE_FINISHED;
    screen_dirty = true;

    printf("\n================================\n");
    printf("          MAZE SOLVED\n");
    printf("================================\n");

    status_led_blink_start(5U, 250U, 250U, true);
}

/* ------------------------------------------------------------------------- */
/* Step completion                                                           */
/* ------------------------------------------------------------------------- */

static void complete_step(void) {
    last_junction_ms = HAL_GetTick();
    line_lost_tracking = false;
    line_lost_ms = 0;
    junction_latched = true;
    status_led_off();

    if (phase == LMS_PHASE_EXPLORE) {
        printf("EXPLORATION STEP COMPLETE\n");
    }

    control_maze_resume();
    state = LMS_STATE_FOLLOW;
    screen_dirty = true;
}

/* ------------------------------------------------------------------------- */
/* Turn state machine helpers                                                */
/* ------------------------------------------------------------------------- */

static void start_turn_action(char action) {
    printf("EXECUTING: %c\n", action);

    if (action == 'S') {
        control_stop();
        control_maze_reset_pid();
        complete_step();
        return;
    }

    if (action != 'L' && action != 'R' && action != 'B') {
        enter_error("INVALID ROUTE TOKEN", "BAD ROUTE");
        return;
    }

    turn_left = (action == 'L');
    turn_center_was_lost = false;
    turn_start_ms = HAL_GetTick();
    turn_blind_end_ms = turn_start_ms + MAZE_BLIND_SPIN_MS;

    if (turn_left) {
        control_set_open_loop(-MAZE_TURN_SPEED, MAZE_TURN_SPEED);
    } else {
        control_set_open_loop(MAZE_TURN_SPEED, -MAZE_TURN_SPEED);
    }

    state = LMS_STATE_TURN_BLIND;
    screen_dirty = true;
}

/* ------------------------------------------------------------------------- */
/* Node entry helpers                                                        */
/* ------------------------------------------------------------------------- */

static void begin_probe(const sensor_snapshot_t *snap) {
    probe_left_seen = maze_left_branch_detected(snap);
    probe_right_seen = maze_right_branch_detected(snap);
    probe_straight_seen = maze_straight_detected(snap);

    state = LMS_STATE_PROBE_START;
    screen_dirty = true;
}

static void handle_explore_node(maze_case_t c,
                                const sensor_snapshot_t *snap) {
    control_stop();
    status_led_on();
    screen_dirty = true;

    if (c == MAZE_CASE_DEAD_END) {
        printf("DEAD END\n");
        if (!maze_record_move('B')) {
            enter_error("PATH MEMORY FULL", "PATH FULL");
            return;
        }
        start_turn_action('B');
        return;
    }

    begin_probe(snap);
}

static void handle_solve_node(maze_case_t c, const sensor_snapshot_t *snap) {
    control_stop();
    screen_dirty = true;

    if (c == MAZE_CASE_DEAD_END) {
        char next = 0;

        if (maze_shortest_get(solve_index, &next) && next == 'B') {
            solve_index++;
            printf("SOLVE: U-TURN\n");
            start_turn_action(next);
            return;
        }

        enter_error("UNEXPECTED DEAD END", "BAD DEAD END");
        return;
    }

    begin_probe(snap);
}

/* ------------------------------------------------------------------------- */
/* Exploration / solve start                                                 */
/* ------------------------------------------------------------------------- */

static void start_exploration(void) {
    maze_reset_paths();
    solve_index = 0U;
    last_junction_ms = HAL_GetTick();
    line_lost_tracking = false;
    line_lost_ms = 0;
    junction_latched = false;
    phase = LMS_PHASE_EXPLORE;

    control_maze_start(MAZE_START_SPEED, MAZE_LINE_SPEED, MAZE_KP_DEFAULT,
                       MAZE_KI_DEFAULT, MAZE_KD_DEFAULT);
    status_led_off();

    printf("\nEXPLORATION STARTED\n");

    state = LMS_STATE_FOLLOW;
    screen_dirty = true;
}

static void start_solve(void) {
    solve_index = 0U;
    last_junction_ms = HAL_GetTick();
    line_lost_tracking = false;
    line_lost_ms = 0;
    junction_latched = false;
    phase = LMS_PHASE_SOLVE;

    control_maze_start(MAZE_START_SPEED, MAZE_LINE_SPEED, MAZE_KP_DEFAULT,
                       MAZE_KI_DEFAULT, MAZE_KD_DEFAULT);
    status_led_off();

    printf("\nSHORTEST PATH SOLVING STARTED\n");

    state = LMS_STATE_FOLLOW;
    screen_dirty = true;
}

/* ------------------------------------------------------------------------- */
/* Follow / detection                                                        */
/* ------------------------------------------------------------------------- */

static void follow_step(void) {
    sensor_snapshot_t snap;
    sensor_get_snapshot(&snap);

    maze_case_t c = maze_detect_case(&snap);
    uint32_t now = HAL_GetTick();
    bool junction = maze_is_junction(c) || maze_wide_surface_detected(&snap);

    if (junction) {
        line_lost_tracking = false;

        if (!junction_latched &&
            (uint32_t)(now - last_junction_ms) > MAZE_JUNCTION_COOLDOWN_MS) {
            junction_latched = true;

            if (phase == LMS_PHASE_EXPLORE) {
                handle_explore_node(c, &snap);
            } else {
                handle_solve_node(c, &snap);
            }
        }
        return;
    }

    if (c != MAZE_CASE_DEAD_END) {
        junction_latched = false;
    }

    if (c == MAZE_CASE_DEAD_END) {
        if (!line_lost_tracking) {
            line_lost_tracking = true;
            line_lost_ms = now;
        }

        if (!junction_latched &&
            (uint32_t)(now - line_lost_ms) >= MAZE_DEAD_END_CONFIRM_MS &&
            (uint32_t)(now - last_junction_ms) > MAZE_JUNCTION_COOLDOWN_MS) {
            junction_latched = true;
            line_lost_tracking = false;
            line_lost_ms = 0;

            if (phase == LMS_PHASE_EXPLORE) {
                handle_explore_node(MAZE_CASE_DEAD_END, &snap);
            } else {
                handle_solve_node(MAZE_CASE_DEAD_END, &snap);
            }
        }
        return;
    }

    line_lost_tracking = false;
    line_lost_ms = 0;
}

/* ------------------------------------------------------------------------- */
/* Probe state machine                                                       */
/* ------------------------------------------------------------------------- */

static void probe_start(void) {
    sensor_snapshot_t snap;
    sensor_get_snapshot(&snap);

    probe_left_seen |= maze_left_branch_detected(&snap);
    probe_right_seen |= maze_right_branch_detected(&snap);
    probe_straight_seen |= maze_straight_detected(&snap);

    probe_before_mask = maze_mask(&snap);
    for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
        probe_before[i] = snap.value[i];
    }

    control_set_open_loop(MAZE_INCH_SPEED, MAZE_INCH_SPEED);
    probe_start_ms = HAL_GetTick();
    state = LMS_STATE_PROBE_RUN;
}

static void probe_run(void) {
    sensor_snapshot_t snap;
    sensor_get_snapshot(&snap);

    if (maze_left_branch_detected(&snap)) {
        probe_left_seen = true;
    }
    if (maze_right_branch_detected(&snap)) {
        probe_right_seen = true;
    }
    if (maze_straight_detected(&snap)) {
        probe_straight_seen = true;
    }

    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - probe_start_ms) >= MAZE_END_PROBE_MS) {
        control_stop();
        probe_settle_start_ms = now;
        state = LMS_STATE_PROBE_SETTLE;
    }
}

static void probe_settle(void) {
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - probe_settle_start_ms) < MAZE_END_SETTLE_MS) {
        return;
    }

    sensor_snapshot_t snap;
    sensor_get_snapshot(&snap);

    int average_diff = maze_probe_average_diff(probe_before, &snap);
    uint8_t mask_changes =
        maze_count_mask_changes(probe_before_mask, maze_mask(&snap));
    bool broad = maze_wide_surface_detected(&snap);

    printf("END DIFF: %d MASK CHANGE: %u BROAD: %d\n", average_diff,
           (unsigned)mask_changes, broad ? 1 : 0);

    bool stable = (average_diff <= MAZE_END_AVG_DIFF) &&
                  (mask_changes <= MAZE_END_MAX_MASK_CHANGES);
    bool endpoint = stable && broad;

    if (endpoint) {
        if (phase == LMS_PHASE_EXPLORE) {
            finish_exploration();
        } else {
            finish_solve();
        }
        return;
    }

    state = (phase == LMS_PHASE_EXPLORE) ? LMS_STATE_DECIDE_EXPLORE
                                         : LMS_STATE_DECIDE_SOLVE;
}

static void decide_explore(void) {
    char action = 'S';

    if (probe_left_seen) {
        action = 'L';
    } else if (probe_straight_seen) {
        action = 'S';
    } else if (probe_right_seen) {
        action = 'R';
    } else {
        action = 'B';
    }

    if (!maze_record_move(action)) {
        enter_error("PATH MEMORY FULL", "PATH FULL");
        return;
    }

    start_turn_action(action);
}

static void decide_solve(void) {
    char action = 0;

    if (solve_index >= maze_shortest_length() ||
        !maze_shortest_get(solve_index, &action)) {
        enter_error("ROUTE EXHAUSTED", "ROUTE EXHAUSTED");
        return;
    }

    solve_index++;
    printf("SOLVE STEP %u: %c\n", (unsigned)solve_index, action);
    start_turn_action(action);
}

/* ------------------------------------------------------------------------- */
/* Turn state machine                                                        */
/* ------------------------------------------------------------------------- */

static void turn_step(void) {
    uint32_t now = HAL_GetTick();

    switch (state) {
    case LMS_STATE_TURN_BLIND:
        if ((int32_t)(now - turn_blind_end_ms) < 0) {
            return;
        }
        state = LMS_STATE_TURN_SEEK;
        return;

    case LMS_STATE_TURN_SEEK: {
        if ((uint32_t)(now - turn_start_ms) >= MAZE_TURN_TIMEOUT_MS) {
            control_stop();
            printf("TURN TIMEOUT\n");
            enter_error(phase == LMS_PHASE_EXPLORE
                            ? "EXPLORATION TURN FAILED"
                            : "SOLVE TURN FAILED",
                        "TURN FAILED");
            return;
        }

        sensor_snapshot_t snap;
        sensor_get_snapshot(&snap);

        bool center = maze_center_on_line(&snap);
        if (!center) {
            turn_center_was_lost = true;
        }

        if (turn_center_was_lost && center) {
            control_stop();
            turn_settle_start_ms = now;
            state = LMS_STATE_TURN_SETTLE;
        }
        return;
    }

    case LMS_STATE_TURN_SETTLE:
        if ((uint32_t)(now - turn_settle_start_ms) < MAZE_TURN_SETTLE_MS) {
            return;
        }
        control_maze_reset_pid();
        complete_step();
        return;

    default:
        return;
    }
}

/* ------------------------------------------------------------------------- */
/* Public API                                                                */
/* ------------------------------------------------------------------------- */

static bool is_active_state(void) {
    return state == LMS_STATE_FOLLOW || state == LMS_STATE_PROBE_START ||
           state == LMS_STATE_PROBE_RUN || state == LMS_STATE_PROBE_SETTLE ||
           state == LMS_STATE_DECIDE_EXPLORE ||
           state == LMS_STATE_DECIDE_SOLVE ||
           state == LMS_STATE_TURN_BLIND || state == LMS_STATE_TURN_SEEK ||
           state == LMS_STATE_TURN_SETTLE ||
           state == LMS_STATE_WAIT_TO_SOLVE;
}

void maze_run_init(void) {
    control_stop();
    maze_reset_paths();

    state = LMS_STATE_WAIT_CALIBRATE;
    phase = LMS_PHASE_EXPLORE;

    last_junction_ms = 0;
    line_lost_ms = 0;
    line_lost_tracking = false;
    junction_latched = false;
    solve_index = 0;

    probe_left_seen = false;
    probe_right_seen = false;
    probe_straight_seen = false;
    probe_before_mask = 0;

    turn_left = false;
    turn_center_was_lost = false;
    turn_start_ms = 0;
    turn_blind_end_ms = 0;
    turn_settle_start_ms = 0;

    error_line[0] = '\0';
    screen_dirty = true;

    status_led_off();
    printf("\nLMS MODE\nPRESS BTN1 TO CALIBRATE\n");
}

bool maze_run_task(void) {
    uint8_t ev = buttons_take_events();

    /* BTN1 is the emergency stop in every active phase. */
    if ((ev & BTN_EVT_BTN1_PRESS) && is_active_state()) {
        enter_error("EMERGENCY STOP", "EMERGENCY STOP");
        refresh_screen();
        return false;
    }

    switch (state) {
    case LMS_STATE_WAIT_CALIBRATE:
        if (ev & BTN_EVT_BTN1_PRESS) {
            printf("CALIBRATION START\n");
            status_led_on();
            control_start_calibration();
            state = LMS_STATE_CALIBRATING;
            screen_dirty = true;
        }
        break;

    case LMS_STATE_CALIBRATING:
        if (control_calibration_done()) {
            status_led_off();
            sensor_log_calibration();
            printf("CALIBRATION COMPLETE\n");
            state = LMS_STATE_WAIT_START;
            screen_dirty = true;
        }
        break;

    case LMS_STATE_WAIT_START:
        if (ev & BTN_EVT_BTN1_PRESS) {
            printf("CALIBRATION START\n");
            status_led_on();
            control_start_calibration();
            state = LMS_STATE_CALIBRATING;
            screen_dirty = true;
        } else if (ev & BTN_EVT_BTN2_PRESS) {
            start_exploration();
        }
        break;

    case LMS_STATE_FOLLOW:
        follow_step();
        break;

    case LMS_STATE_PROBE_START:
        probe_start();
        break;

    case LMS_STATE_PROBE_RUN:
        probe_run();
        break;

    case LMS_STATE_PROBE_SETTLE:
        probe_settle();
        break;

    case LMS_STATE_DECIDE_EXPLORE:
        decide_explore();
        break;

    case LMS_STATE_DECIDE_SOLVE:
        decide_solve();
        break;

    case LMS_STATE_TURN_BLIND:
    case LMS_STATE_TURN_SEEK:
    case LMS_STATE_TURN_SETTLE:
        turn_step();
        break;

    case LMS_STATE_WAIT_TO_SOLVE:
        if (ev & BTN_EVT_BTN2_PRESS) {
            start_solve();
        }
        break;

    case LMS_STATE_FINISHED:
    case LMS_STATE_ERROR:
        refresh_screen();
        if (ev & BTN_EVT_BTN2_PRESS) {
            status_led_off();
            printf("LMS RETURN TO MENU\n");
            return true;
        }
        return false;

    default:
        state = LMS_STATE_ERROR;
        screen_dirty = true;
        break;
    }

    refresh_screen();
    return false;
}
