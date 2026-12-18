#include "log.h"
#include "main.h"

#include <stdbool.h>

extern UART_HandleTypeDef huart2;

#define LOG_RING_SIZE 1024U

static volatile uint8_t ring[LOG_RING_SIZE];
static volatile uint16_t head = 0;
static volatile uint16_t tail = 0;
static volatile uint16_t count = 0;
static volatile bool tx_busy = false;
static volatile uint16_t tx_len = 0;
static bool uart_ready = false;

void log_init(void) {
    head = 0;
    tail = 0;
    count = 0;
    tx_busy = false;
    tx_len = 0;
    uart_ready = true;
}

void log_write(const char *data, size_t len) {
    if (!uart_ready || data == 0 || len == 0U) {
        return;
    }

    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    for (size_t i = 0; i < len && count < LOG_RING_SIZE; i++) {
        ring[tail] = (uint8_t)data[i];
        tail = (uint16_t)((tail + 1U) % LOG_RING_SIZE);
        count++;
    }

    if (primask == 0U) {
        __enable_irq();
    }
}

void log_task(void) {
    if (!uart_ready || tx_busy || count == 0U) {
        return;
    }

    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    if (tx_busy || count == 0U) {
        if (primask == 0U) {
            __enable_irq();
        }
        return;
    }

    uint16_t len = count;
    if ((uint32_t)head + len > LOG_RING_SIZE) {
        len = (uint16_t)(LOG_RING_SIZE - head);
    }

    tx_busy = true;
    tx_len = len;

    if (primask == 0U) {
        __enable_irq();
    }

    if (HAL_UART_Transmit_IT(&huart2, (uint8_t *)&ring[head], len) !=
        HAL_OK) {
        __disable_irq();
        tx_busy = false;
        tx_len = 0;
        if (primask == 0U) {
            __enable_irq();
        }
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        uint16_t len = tx_len;
        head = (uint16_t)((head + len) % LOG_RING_SIZE);
        count = (count >= len) ? (uint16_t)(count - len) : 0U;
        tx_len = 0;
        tx_busy = false;
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart->Instance == USART2) {
        tx_busy = false;
        tx_len = 0;
    }
}
