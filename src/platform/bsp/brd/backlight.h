/**
 * @file       backlight.h
 * @brief      LCD Backlight Controller for 32Blit console
 * @details    Drives the backlight via TIM15 Channel 1 on PE5 with active-LOW PWM.
 *             Setting CCR > period fully disables the output (backlight OFF).
 *             Never disable the TIM CCER channel on open-drain + pull-up pins
 *             as the pull-up will drive the output HIGH (backlight FULL ON).
 */
#ifndef BSP_BRD_BACKLIGHT_H
#define BSP_BRD_BACKLIGHT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void bsp_backlight_init(void);
void bsp_backlight_set(uint8_t value);

#ifdef __cplusplus
}
#endif

#endif /* BSP_BRD_BACKLIGHT_H */
