#ifndef BSP_BRD_VIBE_H
#define BSP_BRD_VIBE_H

#include <stdint.h>

/**
 * @brief Initialize vibration motor (TIM4 PWM)
 */
void bsp_vibe_init(void);

/**
 * @brief Set vibration intensity (0-255)
 */
void bsp_vibe_set(uint8_t intensity);

#endif // BSP_BRD_VIBE_H
