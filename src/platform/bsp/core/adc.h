#ifndef BSP_ADC_H
#define BSP_ADC_H

#include "stm32h7xx_hal.h"

extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc3;
extern DMA_HandleTypeDef hdma_adc1;
extern DMA_HandleTypeDef hdma_adc3;

typedef enum {
    ADC_CHANNEL_JOYSTICK_X,
    ADC_CHANNEL_JOYSTICK_Y,
    ADC_CHANNEL_HACK_LEFT,
    ADC_CHANNEL_HACK_RIGHT,
    ADC_CHANNEL_BATTERY
} bsp_adc_channel_t;

/**
 * @brief Initialize ADC1 and ADC3 with DMA
 */
void bsp_adc_init(void);

/**
 * @brief Read raw 16-bit value from a channel
 */
uint16_t bsp_adc_read_raw(bsp_adc_channel_t ch);
float bsp_adc_read_normalized(bsp_adc_channel_t ch);

#endif // BSP_ADC_H
