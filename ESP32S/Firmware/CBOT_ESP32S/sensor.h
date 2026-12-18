#pragma once

#include <Arduino.h>
#include "config.h"

typedef struct {
    uint16_t raw[SENSOR_COUNT];
    int16_t value[SENSOR_COUNT];   /* calibrated 0..1000 */
    uint16_t active_mask;          /* bit i set when value[i] > 500 */
    int position;                  /* LFR position 0..15000 */
    uint8_t on_line;
    uint32_t seq;
} sensor_snapshot_t;

/* 16-channel mux scan + calibration + weighted position pipeline. */
void sensorInit(void);
void sensorCalibrationStart(uint32_t durationMs);
bool sensorCalibrationDone(void);
void sensorLogCalibration(void);
void sensorTick(void);
void sensorGetSnapshot(sensor_snapshot_t *out);
uint32_t sensorGetSeq(void);
void sensorTask(void *arg);
