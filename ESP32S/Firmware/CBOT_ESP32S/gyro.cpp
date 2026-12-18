#include "gyro.h"

#include <Wire.h>

#include "config.h"
#include "i2c_bus.h"
#include "log.h"

static uint8_t g_mpuAddr = 0x68;
static bool g_gyroReady = false;
static float g_gyroBiasDps = 0.0f;

static bool mpuWriteReg(uint8_t reg, uint8_t val) {
    if (!i2cLock(pdMS_TO_TICKS(10))) return false;
    Wire.beginTransmission(g_mpuAddr);
    Wire.write(reg);
    Wire.write(val);
    uint8_t err = Wire.endTransmission();
    i2cUnlock();
    return err == 0;
}

static bool mpuReadRegs(uint8_t reg, uint8_t *buf, size_t len) {
    if (!i2cLock(pdMS_TO_TICKS(2))) return false;
    Wire.beginTransmission(g_mpuAddr);
    Wire.write(reg);
    bool ok = (Wire.endTransmission(false) == 0);
    if (ok) {
        size_t got = Wire.requestFrom((uint8_t)g_mpuAddr, len, (bool)true);
        if (got == len) {
            for (size_t i = 0; i < len; i++) buf[i] = (uint8_t)Wire.read();
        } else {
            ok = false;
        }
    }
    i2cUnlock();
    return ok;
}

static bool gyroReadRawZ(int16_t *rawOut) {
    uint8_t buf[2];
    if (!mpuReadRegs(0x47, buf, 2)) return false;
    *rawOut = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    return true;
}

bool gyroReadYawRate(float *dpsOut) {
    if (!g_gyroReady) {
        *dpsOut = 0.0f;
        return false;
    }
    int16_t raw = 0;
    if (!gyroReadRawZ(&raw)) {
        *dpsOut = 0.0f;
        return false;
    }
    /* GYRO_CONFIG = +/-500 dps -> 65.5 LSB/(deg/s). */
    *dpsOut = ((float)raw / 65.5f) * GYRO_Z_SIGN - g_gyroBiasDps;
    return true;
}

void gyroInit(void) {
    g_gyroReady = false;
    g_gyroBiasDps = 0.0f;

    uint8_t who = 0;
    bool found = false;
    const uint8_t candidates[] = {0x68, 0x69};
    for (size_t i = 0; i < sizeof(candidates); i++) {
        g_mpuAddr = candidates[i];
        if (mpuReadRegs(0x75, &who, 1) && who != 0x00 && who != 0xFF) {
            found = true;
            break;
        }
    }
    if (!found) {
        logPrintf("MPU6050 not found - IR-derivative fallback active\n");
        return;
    }

    mpuWriteReg(0x6B, 0x80);   /* device reset */
    delay(100);
    mpuWriteReg(0x6B, 0x01);   /* wake, PLL with X gyro reference */
    delay(10);
    mpuWriteReg(0x19, 0x00);   /* SMPLRT_DIV = 0 -> 1 kHz with DLPF */
    mpuWriteReg(0x1A, 0x03);   /* DLPF_CFG = 3 -> ~42 Hz gyro bandwidth */
    mpuWriteReg(0x1B, 0x08);   /* GYRO_CONFIG = +/-500 dps */
    mpuWriteReg(0x38, 0x00);   /* disable data-ready interrupt */
    delay(20);

    /* Estimate zero-rate bias while the robot is stationary at boot. */
    int32_t sum = 0;
    int count = 0;
    for (int i = 0; i < 200; i++) {
        int16_t raw = 0;
        if (gyroReadRawZ(&raw)) {
            sum += raw;
            count++;
        }
        delayMicroseconds(400);
    }
    if (count > 0) {
        float avgRaw = (float)sum / (float)count;
        g_gyroBiasDps = (avgRaw / 65.5f) * GYRO_Z_SIGN;
        g_gyroReady = true;
        logPrintf("MPU6050 @0x%02X ready, WHO=0x%02X, bias=%.2f dps\n",
                  g_mpuAddr, who, g_gyroBiasDps);
    } else {
        logPrintf("MPU6050 init read failed - IR-derivative fallback active\n");
    }
}
