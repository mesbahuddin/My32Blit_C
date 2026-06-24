/**
 * @file       display.h
 * @brief      LCD display pipeline controller for the 32blit BSP
 * @details    Supports three screen modes: hires (320x240), lores (160x120),
 *             and hires_palette (320x240 with CLUT). Uses async DMA2D with
 *             interrupt-driven multi-step pipeline matching the reference SDK.
 */
#ifndef BSP_BRD_DISPLAY_H
#define BSP_BRD_DISPLAY_H

#include "stm32h7xx_hal.h"
#include "engine/graphics/pixel_format.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Initialize the LCD display pipeline (SPI4, LTDC, DMA2D)
 */
void bsp_display_init(void);

/**
 * @brief  Get pointer to the active back buffer (render buffer)
 * @return Pointer to framebuffer (format depends on current screen mode)
 */
uint8_t* bsp_display_get_framebuffer(void);

/**
 * @brief  Enable VBlank interrupt and wait for DMA2D flip completion
 * @details Call after rendering. Applies deferred screen mode changes.
 */
void bsp_display_flip(void);

/**
 * @brief  Clear the back buffer with a solid color using DMA2D
 * @param  color RGB565 color value
 */
void bsp_display_clear(uint16_t color);

/**
 * @brief  Request a screen mode change (applied at next VBlank)
 */
void bsp_display_set_mode(blit_screen_mode_t mode, blit_pixel_format_t fmt);

/**
 * @brief  Set the palette for palette-indexed screen modes
 * @param  colours  Array of ARGB8888 palette entries (4 bytes each)
 * @param  num_cols Number of palette entries (max 256)
 */
void bsp_display_set_palette(const uint8_t *colours, int num_cols);

/**
 * @brief  Get current active screen mode
 */
blit_screen_mode_t bsp_display_get_mode(void);

/**
 * @brief  Get current active pixel format
 */
blit_pixel_format_t bsp_display_get_format(void);

/**
 * @brief  Get pointer to the current palette buffer
 */
const uint8_t* bsp_display_get_palette(void);

#ifdef __cplusplus
}
#endif

#endif /* BSP_BRD_DISPLAY_H */
