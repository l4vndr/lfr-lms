#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "pid.h"

#define CONTROL_TICK_HZ            1000U
#define CALIBRATION_SPIN_SPEED     100
#define LFR_KP_DEFAULT             0.05f
#define LFR_KI_DEFAULT             0.0f
#define LFR_KD_DEFAULT             2.4f
#define LFR_SPEED_DEFAULT          150
#define MAZE_START_SPEED           30
#define MAZE_LINE_SPEED            120
#define MAZE_KP_DEFAULT            0.06f
#define MAZE_KI_DEFAULT            0.0f
#define MAZE_KD_DEFAULT            1.0f
#define MAZE_RAMP_INTERVAL_TICKS   2U

/*
 * Prioritised control layer.
 *
 * control_tick() is called from SysTick_Handler at 1 kHz (highest priority).
 * It processes the latest sensor scan, runs the selected control loop, and
 * writes the motor outputs. Higher-level application tasks only change the
 * control mode / configuration and never write motors directly.
 */

void control_init(void);
void control_tick(void);

/* Calibration ------------------------------------------------------------ */
void control_start_calibration(void);
bool control_is_calibrating(void);
bool control_calibration_done(void);

/* Open-loop commands used by the maze turn/probe state machines ---------- */
void control_stop(void);
void control_set_open_loop(int left, int right);

/* LFR controller --------------------------------------------------------- */
void control_lfr_start(float kp, float ki, float kd, int base_speed);
void control_lfr_set_gains(float kp, float ki, float kd);
void control_lfr_set_base_speed(int base_speed);
void control_lfr_get_config(pid_t *pid_out, int *base_speed);

/* LMS maze line-follow controller --------------------------------------- */
void control_maze_start(int start_speed, int target_speed, float kp, float ki,
                        float kd);
void control_maze_resume(void);
void control_maze_reset_pid(void);
void control_maze_set_target_speed(int target_speed);
