#pragma once

#include <stdint.h>

#include "stm32f3xx_hal.h"

extern GPIO_TypeDef test_gpio_port;

#define BTN1_GPIO_Port (&test_gpio_port)
#define BTN1_Pin       1U
#define BTN2_GPIO_Port (&test_gpio_port)
#define BTN2_Pin       2U

static inline uint32_t __get_PRIMASK(void) {
    return 0U;
}

static inline void __disable_irq(void) {}
static inline void __enable_irq(void) {}
