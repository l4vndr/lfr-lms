#include "i2c_bus.h"

static SemaphoreHandle_t g_i2cMutex = NULL;

void i2cBusInit(void) {
    if (g_i2cMutex == NULL) g_i2cMutex = xSemaphoreCreateMutex();
}

bool i2cLock(TickType_t timeout) {
    if (g_i2cMutex == NULL) return false;
    return xSemaphoreTake(g_i2cMutex, timeout) == pdTRUE;
}

void i2cUnlock(void) {
    if (g_i2cMutex != NULL) xSemaphoreGive(g_i2cMutex);
}
