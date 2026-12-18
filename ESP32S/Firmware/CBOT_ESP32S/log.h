#pragma once

#include <Arduino.h>
#include <stddef.h>

/* Non-blocking serial log backed by a 2048-byte FreeRTOS stream buffer.
 * logPrintf() formats into the stream; logTask() drains it into the UART
 * when there is space. */
void logInit(void);
void logWrite(const char *data, size_t len);
void logPrintf(const char *fmt, ...);
void logTask(void);
