#include "sensor.h"

#include <string.h>

#include "log.h"
#include "sync.h"

static portMUX_TYPE g_scanMux = portMUX_INITIALIZER_UNLOCKED;

static const int g_sensorPositions[SENSOR_COUNT] = {
    0, 1000, 2000, 3000, 4000, 5000, 6000, 7000,
    8000, 9000, 10000, 11000, 12000, 13000, 14000, 15000
};

/* Double-buffered raw scan written by sensorTask. */
static uint16_t g_rawBuf[2][SENSOR_COUNT];
static volatile uint8_t g_readyIdx = 0;
static volatile uint16_t g_scanSeq = 0;

static uint16_t g_lastScanSeq = 0;
static int g_minValues[SENSOR_COUNT];
static int g_maxValues[SENSOR_COUNT];

static sensor_snapshot_t g_snapshot;
static sensor_snapshot_t g_publicSnapshot;

static int g_posHistory[SENSOR_POS_HISTORY_LEN];
static int g_posIndex = 0;
static long g_posSum = 7500L * SENSOR_POS_HISTORY_LEN;
static int g_lastPositionAvg = SENSOR_POSITION_CENTER;

static uint32_t g_sensorMs = 0;
static uint32_t g_calibrationStartMs = 0;
static uint32_t g_calibrationDurationMs = SENSOR_CALIBRATION_MS;
static volatile bool g_calibrationRunning = false;
static volatile bool g_calibrationComplete = false;

static void muxSelect(uint8_t ch) {
    digitalWrite(PIN_IR_S0, (ch & 1U) ? HIGH : LOW);
    digitalWrite(PIN_IR_S1, (ch & 2U) ? HIGH : LOW);
    digitalWrite(PIN_IR_S2, (ch & 4U) ? HIGH : LOW);
    digitalWrite(PIN_IR_S3, (ch & 8U) ? HIGH : LOW);
}

static int mapSensor(uint16_t raw, int inMin, int inMax) {
    if (inMax <= inMin) return 0;
    int v = ((int)raw - inMin) * 1000 / (inMax - inMin);
    if (v < 0) v = 0;
    if (v > 1000) v = 1000;
#if SENSOR_LINE_INVERTED
    v = 1000 - v;
#endif
    return v;
}

static void resetPositionHistory(void) {
    for (unsigned i = 0; i < SENSOR_POS_HISTORY_LEN; i++) {
        g_posHistory[i] = SENSOR_POSITION_CENTER;
    }
    g_posSum = 7500L * SENSOR_POS_HISTORY_LEN;
    g_posIndex = 0;
    g_lastPositionAvg = SENSOR_POSITION_CENTER;
}

static int updatePositionAverage(int newPos) {
    g_posSum -= g_posHistory[g_posIndex];
    g_posHistory[g_posIndex] = newPos;
    g_posSum += newPos;
    g_posIndex++;
    if (g_posIndex >= (int)SENSOR_POS_HISTORY_LEN) g_posIndex = 0;
    return (int)(g_posSum / (long)SENSOR_POS_HISTORY_LEN);
}

static void processLatestScan(const uint16_t raw[SENSOR_COUNT]) {
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        g_snapshot.raw[i] = raw[i];
    }

    if (g_calibrationRunning) {
        for (unsigned i = 0; i < SENSOR_COUNT; i++) {
            if ((int)raw[i] < g_minValues[i]) g_minValues[i] = (int)raw[i];
            if ((int)raw[i] > g_maxValues[i]) g_maxValues[i] = (int)raw[i];
        }
    }

    uint16_t activeMask = 0;
    long weightedSum = 0;
    long valueSum = 0;
    bool onLine = false;

    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        int v = mapSensor(raw[i], g_minValues[i], g_maxValues[i]);
        g_snapshot.value[i] = (int16_t)v;

        if (v > 500) {
            activeMask |= (uint16_t)(1U << i);
            onLine = true;
        }
        if (v > 50) {
            weightedSum += (long)v * g_sensorPositions[i];
            valueSum += v;
        }
    }

    g_snapshot.active_mask = activeMask;
    g_snapshot.on_line = onLine ? 1U : 0U;

    if (!onLine) {
        g_snapshot.position =
            (g_lastPositionAvg < SENSOR_POSITION_CENTER) ? SENSOR_POSITION_MIN
                                                         : SENSOR_POSITION_MAX;
    } else if (valueSum > 0) {
        int position = (int)(weightedSum / valueSum);
        g_lastPositionAvg = updatePositionAverage(position);
        g_snapshot.position = position;
    } else {
        g_snapshot.position = SENSOR_POSITION_CENTER;
    }

    g_snapshot.seq = g_snapshot.seq + 1;

    portENTER_CRITICAL(&g_stateMux);
    g_publicSnapshot = g_snapshot;
    portEXIT_CRITICAL(&g_stateMux);
}

void sensorInit(void) {
    pinMode(PIN_IR_S0, OUTPUT);
    pinMode(PIN_IR_S1, OUTPUT);
    pinMode(PIN_IR_S2, OUTPUT);
    pinMode(PIN_IR_S3, OUTPUT);
    pinMode(PIN_IR_ADC, INPUT);

    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);

    memset(&g_snapshot, 0, sizeof(g_snapshot));
    memset(&g_publicSnapshot, 0, sizeof(g_publicSnapshot));

    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        g_minValues[i] = 0;
        g_maxValues[i] = 4095;
    }

    resetPositionHistory();
    g_readyIdx = 0;
    g_scanSeq = 0;
    g_lastScanSeq = 0;
    g_sensorMs = 0;
    g_calibrationRunning = false;
    g_calibrationComplete = false;
    muxSelect(0);
}

void sensorCalibrationStart(uint32_t durationMs) {
    for (unsigned i = 0; i < SENSOR_COUNT; i++) {
        g_minValues[i] = 4095;
        g_maxValues[i] = 0;
    }
    g_calibrationDurationMs =
        (durationMs == 0U) ? SENSOR_CALIBRATION_MS : durationMs;
    g_calibrationStartMs = g_sensorMs;
    g_calibrationComplete = false;
    g_calibrationRunning = true;
}

bool sensorCalibrationDone(void) { return g_calibrationComplete; }

void sensorLogCalibration(void) {
    char line[128];
    int pos = snprintf(line, sizeof(line), "CAL: ");
    for (unsigned i = 0; i < SENSOR_COUNT && pos < (int)sizeof(line) - 8; i++) {
        int threshold = (g_minValues[i] + g_maxValues[i]) / 2;
        pos += snprintf(line + pos, sizeof(line) - (size_t)pos, "%d ",
                        threshold);
    }
    if (pos < (int)sizeof(line) - 1) {
        line[pos++] = '\n';
        line[pos] = '\0';
    }
    logWrite(line, (size_t)pos);
}

void sensorTick(void) {
    g_sensorMs = g_sensorMs + 1;

    uint16_t raw[SENSOR_COUNT];
    bool haveNew = false;

    portENTER_CRITICAL(&g_scanMux);
    uint16_t seq = g_scanSeq;
    if (seq != g_lastScanSeq) {
        g_lastScanSeq = seq;
        for (unsigned i = 0; i < SENSOR_COUNT; i++) {
            raw[i] = g_rawBuf[g_readyIdx][i];
        }
        haveNew = true;
    }
    portEXIT_CRITICAL(&g_scanMux);

    if (haveNew) {
        processLatestScan(raw);
    }

    if (g_calibrationRunning &&
        (uint32_t)(g_sensorMs - g_calibrationStartMs) >=
            g_calibrationDurationMs) {
        g_calibrationRunning = false;
        g_calibrationComplete = true;
        resetPositionHistory();
    }
}

void sensorGetSnapshot(sensor_snapshot_t *out) {
    portENTER_CRITICAL(&g_stateMux);
    *out = g_publicSnapshot;
    portEXIT_CRITICAL(&g_stateMux);
}

/* Dedicated Core-1 sensor task: continuous double-buffered scan, one scan per
 * 1 ms tick. The 1 kHz control task always consumes the newest full scan. */
void sensorTask(void *arg) {
    (void)arg;
    uint8_t active = 0;

    for (;;) {
        for (uint8_t i = 0; i < SENSOR_COUNT; i++) {
            muxSelect(i);
            delayMicroseconds(SENSOR_MUX_SETTLE_US);
            g_rawBuf[active][i] = (uint16_t)analogRead(PIN_IR_ADC);
        }

        portENTER_CRITICAL(&g_scanMux);
        g_readyIdx = active;
        g_scanSeq = g_scanSeq + 1;
        portEXIT_CRITICAL(&g_scanMux);

        active ^= 1U;
        vTaskDelay(1);
    }
}

uint32_t sensorGetSeq(void) {
    portENTER_CRITICAL(&g_stateMux);
    uint32_t seq = g_publicSnapshot.seq;
    portEXIT_CRITICAL(&g_stateMux);
    return seq;
}
