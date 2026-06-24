#ifndef BSP_AUDIO_H
#define BSP_AUDIO_H

#include "stm32h7xx_hal.h"
#include <stdbool.h>

/**
 * @brief Initialize the DAC and TIM6 for interrupt-driven audio output.
 * @details Configures DAC1 Channel 2 with TIM6 ISR writing directly at ~22050 Hz.
 */
void bsp_audio_init(void);

/**
 * @brief Enable or disable audio output globally.
 */
void bsp_audio_set_enabled(bool enabled);

/**
 * @brief Check if audio output is enabled.
 */
bool bsp_audio_is_enabled(void);

#endif // BSP_AUDIO_H
