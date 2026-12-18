#pragma once

/*
 * Minimal host-side stub for headers that include stm32f3xx_hal.h.
 * Only the types needed by pure logic modules are declared here.
 */

typedef struct {
    int unused;
} ADC_HandleTypeDef;

typedef struct {
    int unused;
} GPIO_TypeDef;

typedef enum {
    GPIO_PIN_RESET = 0U,
    GPIO_PIN_SET
} GPIO_PinState;

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);
