#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>

#define LOG_RING_SIZE 2048U

static StreamBufferHandle_t g_logStream = NULL;

void logInit(void) {
    if (g_logStream != NULL) {
        vStreamBufferDelete(g_logStream);
        g_logStream = NULL;
    }
    g_logStream = xStreamBufferCreate(LOG_RING_SIZE, 1);
}

void logWrite(const char *data, size_t len) {
    if (data == NULL || len == 0U || g_logStream == NULL) return;
    (void)xStreamBufferSend(g_logStream, data, len, 0);
}

void logPrintf(const char *fmt, ...) {
    char buf[192];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n <= 0) return;
    if ((size_t)n > sizeof(buf) - 1U) n = (int)sizeof(buf) - 1U;
    logWrite(buf, (size_t)n);
}

void logTask(void) {
    if (g_logStream == NULL) return;

    for (uint8_t pass = 0; pass < 2; pass++) {
        int space = (int)Serial.availableForWrite();
        if (space <= 0) return;

        uint8_t tmp[128];
        size_t maxLen = (size_t)space;
        if (maxLen > sizeof(tmp)) maxLen = sizeof(tmp);

        size_t n = xStreamBufferReceive(g_logStream, tmp, maxLen, 0);
        if (n == 0U) return;
        Serial.write(tmp, n);
    }
}
