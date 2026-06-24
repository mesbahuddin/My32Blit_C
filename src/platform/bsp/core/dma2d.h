/**
 * @file       dma2d.h
 * @brief      DMA2D (Chrom-Art Accelerator) driver for the 32blit BSP
 */
#ifndef BSP_CORE_DMA2D_H
#define BSP_CORE_DMA2D_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

extern DMA2D_HandleTypeDef hdma2d;

/**
 * @brief  Initialize the DMA2D peripheral
 * @details Configures DMA2D in Memory-to-Memory mode with RGB565 format.
 */
void bsp_dma2d_init(void);

/**
 * @brief  Fill a rectangular region with a solid color using DMA2D
 * @param  pDst     Destination buffer pointer
 * @param  width    Width in pixels
 * @param  height   Height in pixels
 * @param  lineOff  Line offset (pitch) in pixels
 * @param  color    RGB565 color value
 */
void bsp_dma2d_fill(void *pDst, uint32_t width, uint32_t height, uint32_t lineOff, uint32_t color);

/**
 * @brief  Copy a rectangular region using DMA2D
 * @param  pSrc       Source buffer pointer
 * @param  pDst       Destination buffer pointer
 * @param  xSize      Width in pixels
 * @param  ySize      Height in pixels
 * @param  offLineSrc Source line offset (pitch)
 * @param  offLineDst Destination line offset (pitch)
 */
void bsp_dma2d_copy(void *pSrc, void *pDst, int xSize, int ySize, int offLineSrc, int offLineDst);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CORE_DMA2D_H */
