/**
 * @file       ltdc.h
 * @brief      LTDC (LCD-TFT Display Controller) driver for the 32blit BSP
 */
#ifndef BSP_CORE_LTDC_H
#define BSP_CORE_LTDC_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

extern LTDC_HandleTypeDef hltdc;

/**
 * @brief  Initialize the LTDC peripheral
 * @param  fb_address Base address of the framebuffer
 */
void bsp_ltdc_init(uint32_t fb_address);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CORE_LTDC_H */
