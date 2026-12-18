#ifndef SENSOR_H
#define SENSOR_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f3xx_hal.h"

#define SENSOR_COUNT          16U
#define SENSOR_POSITION_MIN   0
#define SENSOR_POSITION_CENTER 7500
#define SENSOR_POSITION_MAX   15000
#define SENSOR_CALIBRATION_MS 3000U
#define SENSOR_POS_HISTORY_LEN 100U

/*
 * Polarity used when converting calibrated values to 0..1000.
 *
 * 0: a line gives a HIGHER raw ADC reading than the background
 *    (matches the original STM32 LFR firmware: raw max -> 1000).
 * 1: a line gives a LOWER raw ADC reading than the background
 *    (raw min -> 1000).
 *
 * Both LFR and LMS share this single polarity setting on the STM32 robot.
 * Flip this macro if the robot sees the line inverted.
 */
#ifndef SENSOR_LINE_INVERTED
#define SENSOR_LINE_INVERTED 0
#endif

typedef struct {
    uint16_t raw[SENSOR_COUNT];
    int16_t value[SENSOR_COUNT];   /* Calibrated 0..1000 */
    uint16_t active_mask;          /* Bit i set when value[i] > 500 */
    int position;                  /* LFR position 0..15000 */
    uint8_t on_line;               /* 1 when any sensor is active */
    uint32_t seq;                  /* Increments on each processed scan */
} sensor_snapshot_t;

void sensor_init(void);

/*
 * Called from the 1 kHz control tick (SysTick ISR).
 * Processes the latest completed scan, updates calibration, and computes the
 * snapshot. Must not block.
 */
void sensor_tick(void);

void sensor_calibration_start(uint32_t duration_ms);
bool sensor_calibration_running(void);
bool sensor_calibration_done(void);
void sensor_log_calibration(void);

/* Copies the latest processed snapshot atomically for lower-priority tasks. */
void sensor_get_snapshot(sensor_snapshot_t *out);

/*
 * Called from ADC1_2_IRQHandler after HAL_ADC_IRQHandler() completes a
 * conversion. Starts the next single conversion on the newly selected mux
 * channel so a preempting SysTick cannot sample a stale channel.
 */
void sensor_adc_start_next(void);

extern ADC_HandleTypeDef hadc1;

#endif /* SENSOR_H */
