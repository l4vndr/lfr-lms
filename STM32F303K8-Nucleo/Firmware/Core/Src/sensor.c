#include "sensor.h"
#include "main.h"
#include <stdio.h>
#include <string.h>

/*
 * 16-channel IR multiplexer scan.
 *
 * The ADC interrupt chains through all 16 multiplexer channels. Completed scans
 * are double-buffered so the 1 kHz control tick can consume the newest complete
 * scan without ever reading a channel that is still being converted.
 */

static const int sensor_positions[SENSOR_COUNT] = {
    0,     1000,  2000,  3000,  4000,  5000,  6000,  7000,
    8000,  9000,  10000, 11000, 12000, 13000, 14000, 15000
};

static volatile uint16_t raw_buf[2][SENSOR_COUNT];
static volatile uint8_t active_buf = 0;
static volatile uint8_t ready_buf = 0;
static volatile uint16_t scan_seq = 0;
static volatile uint8_t mux_idx = 0;
static volatile bool adc_start_pending = false;

static uint16_t last_scan_seq = 0;

static int minValues[SENSOR_COUNT];
static int maxValues[SENSOR_COUNT];

static sensor_snapshot_t snapshot;

static int pos_history[SENSOR_POS_HISTORY_LEN];
static int pos_index = 0;
static long pos_sum = 7500L * SENSOR_POS_HISTORY_LEN;
static int last_position_avg = SENSOR_POSITION_CENTER;

static uint32_t sensor_ms = 0;
static uint32_t calibration_start_ms = 0;
static uint32_t calibration_duration_ms = SENSOR_CALIBRATION_MS;
static volatile bool calibration_running = false;
static volatile bool calibration_complete = false;

static inline void mux_select(uint8_t ch) {
    S0_GPIO_Port->BSRR = (ch & 1U) ? S0_Pin : (S0_Pin << 16);
    S1_GPIO_Port->BSRR = (ch & 2U) ? S1_Pin : (S1_Pin << 16);
    S2_GPIO_Port->BSRR = (ch & 4U) ? S2_Pin : (S2_Pin << 16);
    S3_GPIO_Port->BSRR = (ch & 8U) ? S3_Pin : (S3_Pin << 16);
}

static int map_sensor(uint16_t raw, int in_min, int in_max) {
    if (in_max <= in_min) {
        return 0;
    }

    int v = ((int)raw - in_min) * 1000 / (in_max - in_min);
    if (v < 0) {
        v = 0;
    } else if (v > 1000) {
        v = 1000;
    }

#if SENSOR_LINE_INVERTED
    v = 1000 - v;
#endif

    return v;
}

static void reset_position_history(void) {
    for (unsigned i = 0; i < SENSOR_POS_HISTORY_LEN; i++) {
        pos_history[i] = SENSOR_POSITION_CENTER;
    }
    pos_sum = 7500L * SENSOR_POS_HISTORY_LEN;
    pos_index = 0;
    last_position_avg = SENSOR_POSITION_CENTER;
}

static int update_position_average(int new_pos) {
    pos_sum -= pos_history[pos_index];
    pos_history[pos_index] = new_pos;
    pos_sum += new_pos;

    pos_index++;
    if (pos_index >= (int)SENSOR_POS_HISTORY_LEN) {
        pos_index = 0;
    }

    return (int)(pos_sum / (long)SENSOR_POS_HISTORY_LEN);
}

static void process_latest_scan(void) {
    uint16_t raw[SENSOR_COUNT];

    /* A complete scan is published in ready_buf; active_buf is now free. */
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        raw[i] = raw_buf[ready_buf][i];
        snapshot.raw[i] = raw[i];
    }

    if (calibration_running) {
        for (unsigned i = 0; i < SENSOR_COUNT; i++) {
            if ((int)raw[i] < minValues[i]) {
                minValues[i] = (int)raw[i];
            }
            if ((int)raw[i] > maxValues[i]) {
                maxValues[i] = (int)raw[i];
            }
        }
    }

    uint16_t active_mask = 0;
    long weighted_sum = 0;
    long value_sum = 0;
    bool online = false;

    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        int v = map_sensor(raw[i], minValues[i], maxValues[i]);
        snapshot.value[i] = (int16_t)v;

        if (v > 500) {
            active_mask |= (uint16_t)(1U << i);
            online = true;
        }

        if (v > 50) {
            weighted_sum += (long)v * sensor_positions[i];
            value_sum += v;
        }
    }

    snapshot.active_mask = active_mask;
    snapshot.on_line = online ? 1U : 0U;

    if (!online) {
        /* Keep steering toward the last known side of the line. */
        snapshot.position =
            (last_position_avg < SENSOR_POSITION_CENTER) ? SENSOR_POSITION_MIN
                                                          : SENSOR_POSITION_MAX;
    } else if (value_sum > 0) {
        int position = (int)(weighted_sum / value_sum);
        last_position_avg = update_position_average(position);
        snapshot.position = position;
    } else {
        snapshot.position = SENSOR_POSITION_CENTER;
    }

    snapshot.seq++;
}

void sensor_init(void) {
    memset((void *)&snapshot, 0, sizeof(snapshot));

    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        minValues[i] = 0;
        maxValues[i] = 4095;
    }

    reset_position_history();

    active_buf = 0;
    ready_buf = 0;
    scan_seq = 0;
    last_scan_seq = 0;
    mux_idx = 0;
    adc_start_pending = false;
    sensor_ms = 0;

    calibration_running = false;
    calibration_complete = false;

    /*
     * Calibrate ADC1 once while the controller is idle, then start a single-
     * conversion chain. Each EOC interrupt advances the multiplexer and
     * starts exactly one next conversion, so preemption by the 1 kHz control
     * tick can never leave a stale channel converting.
     */
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
    mux_select(0);
    HAL_ADC_Start_IT(&hadc1);
}

void sensor_calibration_start(uint32_t duration_ms) {
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        minValues[i] = 4095;
        maxValues[i] = 0;
    }

    calibration_duration_ms =
        (duration_ms == 0U) ? SENSOR_CALIBRATION_MS : duration_ms;
    calibration_start_ms = sensor_ms;
    calibration_complete = false;
    calibration_running = true;
}

bool sensor_calibration_running(void) {
    return calibration_running;
}

bool sensor_calibration_done(void) {
    return calibration_complete;
}

void sensor_log_calibration(void) {
    printf("CAL: ");
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        int threshold = (minValues[i] + maxValues[i]) / 2;
        printf("%d ", threshold);
    }
    printf("\n");
}

void sensor_tick(void) {
    sensor_ms++;

    uint16_t seq = scan_seq;
    if (seq != last_scan_seq) {
        last_scan_seq = seq;
        process_latest_scan();
    }

    if (calibration_running &&
        (uint32_t)(sensor_ms - calibration_start_ms) >=
            calibration_duration_ms) {
        calibration_running = false;
        calibration_complete = true;
        reset_position_history();
    }
}

void sensor_get_snapshot(sensor_snapshot_t *out) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    *out = snapshot;
    if (primask == 0U) {
        __enable_irq();
    }
}

/*
 * ADC conversion complete callback.
 *
 * ADC1 runs in single-conversion mode. Each EOC stores the sample taken from
 * the currently selected multiplexer channel, selects the next channel, and
 * requests the next conversion. The 601.5-cycle sample time at 16 MHz (about
 * 37.6 us) gives the multiplexer and sample capacitor ample time to settle,
 * and a full 16-channel scan completes in roughly 0.6 ms.
 *
 * The next conversion is started by sensor_adc_start_next() after
 * HAL_ADC_IRQHandler() has cleared the EOC/EOS flags.
 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
    if (hadc->Instance == ADC1) {
        raw_buf[active_buf][mux_idx] = (uint16_t)HAL_ADC_GetValue(hadc);

        mux_idx++;
        if (mux_idx >= SENSOR_COUNT) {
            /* Publish the completed scan; the next conversion begins on ch 0. */
            ready_buf = active_buf;
            active_buf ^= 1U;
            scan_seq++;
            mux_idx = 0;
        }

        mux_select(mux_idx);
        adc_start_pending = true;
    }
}

void sensor_adc_start_next(void) {
    if (!adc_start_pending) {
        return;
    }

    adc_start_pending = false;
    (void)HAL_ADC_Start_IT(&hadc1);
}
