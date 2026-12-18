#pragma once

#include <stddef.h>

/*
 * Non-blocking debug output over USART2 (ST-Link VCP).
 *
 * printf()/_write() only enqueue bytes into a ring buffer. log_task() hands
 * contiguous chunks to HAL_UART_Transmit_IT() and the USART2 interrupt drains
 * them, so serial logging never stalls the control loop or main state machine.
 */
void log_init(void);
void log_write(const char *data, size_t len);
void log_task(void);
