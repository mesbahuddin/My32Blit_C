/**
 * @file       timers.h
 * @brief      Core hardware timer initialization for the 32Blit console
 * @details    Provides a unified API to initialize the core STM32 hardware 
 *             timers used by various board peripherals. This module abstracts 
 *             away the HAL timer configurations for:
 *             - TIM3: PWM generation for the RGB Status LEDs.
 *             - TIM4: PWM generation for the Vibration Motor.
 *             - TIM15: PWM generation for the LCD Backlight.
 *
 * @author     Antigravity
 * @date       2026-04-24
 */
#ifndef BSP_CORE_TIMERS_H
#define BSP_CORE_TIMERS_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief      Initialize all core system timers for peripheral PWM.
 * @details    This function configures and starts the PWM channels for:
 *             - TIM3 (Channels 2, 3, 4) for the Status LEDs (10kHz).
 *             - TIM4 (Channel 1) for the Vibration Motor (10kHz).
 *             - TIM15 (Channel 1) for the Display Backlight.
 *             
 *             This should be called during `init_stage1()` of the BSP initialization
 *             sequence, after peripheral clocks have been configured.
 *
 * @return     HAL_StatusTypeDef 
 * @retval     HAL_OK     All timers initialized and PWM started successfully.
 * @retval     HAL_ERROR  A HAL configuration call failed.
 */
HAL_StatusTypeDef bsp_timers_init(void);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CORE_TIMERS_H */
