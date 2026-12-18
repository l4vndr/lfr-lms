#include "control.h"
#include "buttons.h"
#include "motor.h"
#include "sensor.h"
#include "stm32f3xx_hal.h"

typedef enum {
    CTRL_IDLE = 0,
    CTRL_CALIBRATING,
    CTRL_OPEN_LOOP,
    CTRL_LFR,
    CTRL_MAZE_LINE
} control_mode_t;

static volatile bool control_ready = false;
static volatile control_mode_t mode = CTRL_IDLE;

static volatile int open_left = 0;
static volatile int open_right = 0;
static volatile bool calibration_done_flag = false;

static int applied_left = 0;
static int applied_right = 0;

/* LFR PID state */
static pid_t lfr_pid = {.kp = LFR_KP_DEFAULT, .ki = LFR_KI_DEFAULT,
                        .kd = LFR_KD_DEFAULT, .prev = 0, .I = 0};
static volatile int lfr_base_speed = LFR_SPEED_DEFAULT;

/* Maze PID state */
static const int maze_weights[SENSOR_COUNT] = {
    7, 6, 5, 4, 3, 2, 1, 0, 0, -1, -2, -3, -4, -5, -6, -7
};
static volatile float maze_kp = MAZE_KP_DEFAULT;
static volatile float maze_ki = MAZE_KI_DEFAULT;
static volatile float maze_kd = MAZE_KD_DEFAULT;
static float maze_prev_error = 0.0f;
static float maze_i = 0.0f;
static int maze_speed = MAZE_START_SPEED;
static int maze_target_speed = MAZE_LINE_SPEED;
static uint32_t maze_ramp_ticks = 0;

static inline uint32_t enter_critical(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

static inline void exit_critical(uint32_t primask) {
    if (primask == 0U) {
        __enable_irq();
    }
}

static void apply_motors(int left, int right) {
    if (left != applied_left) {
        motor_left(left);
        applied_left = left;
    }
    if (right != applied_right) {
        motor_right(right);
        applied_right = right;
    }
}

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void control_init(void) {
    control_ready = false;
    mode = CTRL_IDLE;
    open_left = 0;
    open_right = 0;
    calibration_done_flag = false;

    sensor_init();
    buttons_init();

    motor_left(0);
    motor_right(0);
    applied_left = 0;
    applied_right = 0;

    control_ready = true;
}

/* ------------------------------------------------------------------------- */
/* Calibration                                                               */
/* ------------------------------------------------------------------------- */

void control_start_calibration(void) {
    uint32_t primask = enter_critical();
    calibration_done_flag = false;
    sensor_calibration_start(SENSOR_CALIBRATION_MS);
    mode = CTRL_CALIBRATING;
    exit_critical(primask);
}

bool control_is_calibrating(void) {
    return mode == CTRL_CALIBRATING;
}

bool control_calibration_done(void) {
    return calibration_done_flag;
}

/* ------------------------------------------------------------------------- */
/* Open loop / stop                                                          */
/* ------------------------------------------------------------------------- */

void control_stop(void) {
    uint32_t primask = enter_critical();
    open_left = 0;
    open_right = 0;
    mode = CTRL_IDLE;
    exit_critical(primask);
}

void control_set_open_loop(int left, int right) {
    uint32_t primask = enter_critical();
    open_left = left;
    open_right = right;
    mode = CTRL_OPEN_LOOP;
    exit_critical(primask);
}

/* ------------------------------------------------------------------------- */
/* LFR configuration                                                         */
/* ------------------------------------------------------------------------- */

void control_lfr_start(float kp, float ki, float kd, int base_speed) {
    uint32_t primask = enter_critical();
    lfr_pid.kp = kp;
    lfr_pid.ki = ki;
    lfr_pid.kd = kd;
    lfr_pid.I = 0;
    lfr_pid.prev = 0;
    lfr_base_speed = base_speed;
    mode = CTRL_LFR;
    exit_critical(primask);
}

void control_lfr_set_gains(float kp, float ki, float kd) {
    uint32_t primask = enter_critical();
    lfr_pid.kp = kp;
    lfr_pid.ki = ki;
    lfr_pid.kd = kd;
    exit_critical(primask);
}

void control_lfr_set_base_speed(int base_speed) {
    uint32_t primask = enter_critical();
    lfr_base_speed = clamp_int(base_speed, 0, 255);
    exit_critical(primask);
}

void control_lfr_get_config(pid_t *pid_out, int *base_speed) {
    uint32_t primask = enter_critical();
    if (pid_out != 0) {
        *pid_out = lfr_pid;
    }
    if (base_speed != 0) {
        *base_speed = lfr_base_speed;
    }
    exit_critical(primask);
}

/* ------------------------------------------------------------------------- */
/* Maze line-follow configuration                                            */
/* ------------------------------------------------------------------------- */

void control_maze_start(int start_speed, int target_speed, float kp, float ki,
                        float kd) {
    uint32_t primask = enter_critical();
    maze_kp = kp;
    maze_ki = ki;
    maze_kd = kd;
    maze_prev_error = 0.0f;
    maze_i = 0.0f;
    maze_speed = start_speed;
    maze_target_speed = target_speed;
    maze_ramp_ticks = 0;
    mode = CTRL_MAZE_LINE;
    exit_critical(primask);
}

void control_maze_resume(void) {
    uint32_t primask = enter_critical();
    mode = CTRL_MAZE_LINE;
    exit_critical(primask);
}

void control_maze_reset_pid(void) {
    uint32_t primask = enter_critical();
    maze_prev_error = 0.0f;
    maze_i = 0.0f;
    exit_critical(primask);
}

void control_maze_set_target_speed(int target_speed) {
    uint32_t primask = enter_critical();
    maze_target_speed = target_speed;
    exit_critical(primask);
}

/* ------------------------------------------------------------------------- */
/* Control tick (1 kHz, SysTick ISR)                                         */
/* ------------------------------------------------------------------------- */

static void run_lfr(const sensor_snapshot_t *snap) {
    int error = SENSOR_POSITION_CENTER - snap->position;

    if (error < 500 && error > -500) {
        error = 0;
    }

    int pidv = pid_update(&lfr_pid, error);
    if (pidv < 15 && pidv > -15) {
        pidv = 0;
    }

    int base = lfr_base_speed;
    apply_motors(base - pidv, base + pidv);
}

static void run_maze_line(const sensor_snapshot_t *snap) {
    float error_sum = 0.0f;
    int active = 0;

    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        if (snap->active_mask & (uint16_t)(1U << i)) {
            error_sum += (float)maze_weights[i] * (float)snap->value[i];
            active++;
        }
    }

    if (maze_speed < maze_target_speed) {
        if ((maze_ramp_ticks % MAZE_RAMP_INTERVAL_TICKS) == 0U) {
            maze_speed++;
        }
        maze_ramp_ticks++;
    }

    /* If no sensor is active, hold the last motor output. */
    if (active == 0) {
        return;
    }

    float error = error_sum / (float)active;
    float p = error;
    maze_i += error;
    float d = error - maze_prev_error;
    float pid_value = maze_kp * p + maze_ki * maze_i + maze_kd * d;
    maze_prev_error = error;

    int left = maze_speed - (int)pid_value;
    int right = maze_speed + (int)pid_value;
    left = clamp_int(left, -100, 255);
    right = clamp_int(right, -100, 255);

    apply_motors(left, right);
}

void control_tick(void) {
    if (!control_ready) {
        return;
    }

    sensor_tick();
    buttons_tick();

    switch (mode) {
    case CTRL_IDLE:
        apply_motors(0, 0);
        break;

    case CTRL_CALIBRATING:
        apply_motors(-CALIBRATION_SPIN_SPEED, CALIBRATION_SPIN_SPEED);
        if (sensor_calibration_done()) {
            mode = CTRL_IDLE;
            calibration_done_flag = true;
            apply_motors(0, 0);
        }
        break;

    case CTRL_OPEN_LOOP:
        apply_motors(open_left, open_right);
        break;

    case CTRL_LFR: {
        sensor_snapshot_t snap;
        sensor_get_snapshot(&snap);
        run_lfr(&snap);
        break;
    }

    case CTRL_MAZE_LINE: {
        sensor_snapshot_t snap;
        sensor_get_snapshot(&snap);
        run_maze_line(&snap);
        break;
    }
    }
}
