/**
 * @file       dma2d.c
 * @brief      DMA2D driver implementation
 */
#include "core/dma2d.h"
#include "error_handler.h"

DMA2D_HandleTypeDef hdma2d;

void bsp_dma2d_init(void)
{
    __HAL_RCC_DMA2D_CLK_ENABLE();

    hdma2d.Instance = DMA2D;
    hdma2d.Init.Mode = DMA2D_M2M;
    hdma2d.Init.ColorMode = DMA2D_OUTPUT_RGB565;
    hdma2d.Init.OutputOffset = 0;

    hdma2d.LayerCfg[1].InputOffset = 0;
    hdma2d.LayerCfg[1].InputColorMode = DMA2D_INPUT_RGB565;
    hdma2d.LayerCfg[1].AlphaMode = DMA2D_NO_MODIF_ALPHA;
    hdma2d.LayerCfg[1].InputAlpha = 0;
    hdma2d.LayerCfg[1].AlphaInverted = DMA2D_REGULAR_ALPHA;
    hdma2d.LayerCfg[1].RedBlueSwap = DMA2D_RB_REGULAR;
    hdma2d.LayerCfg[1].ChromaSubSampling = DMA2D_NO_CSS;

    if (HAL_DMA2D_Init(&hdma2d) != HAL_OK) {
        Error_Handler();
    }
    
    if (HAL_DMA2D_ConfigLayer(&hdma2d, 1) != HAL_OK) {
        Error_Handler();
    }
}

void bsp_dma2d_fill(void *pDst, uint32_t width, uint32_t height, uint32_t lineOff, uint32_t color)
{
    /* Using direct register access for performance as in reference */
    DMA2D->CR      = DMA2D_R2M;
    DMA2D->OCOLR   = color;
    DMA2D->OMAR    = (uint32_t)pDst;
    DMA2D->OOR     = lineOff;
    DMA2D->OPFCCR  = DMA2D_OUTPUT_RGB565;
    DMA2D->NLR     = (uint32_t)(width << 16) | (uint16_t)height;

    DMA2D->CR   |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START) {
        /* Busy wait */
    }
}

void bsp_dma2d_copy(void *pSrc, void *pDst, int xSize, int ySize, int offLineSrc, int offLineDst)
{
    DMA2D->CR      = DMA2D_M2M;
    DMA2D->FGMAR   = (uint32_t)pSrc;
    DMA2D->OMAR    = (uint32_t)pDst;
    DMA2D->FGOR    = offLineSrc;
    DMA2D->OOR     = offLineDst;
    DMA2D->FGPFCCR = DMA2D_INPUT_RGB565;
    DMA2D->NLR     = (uint32_t)(xSize << 16) | (uint16_t)ySize;

    DMA2D->CR |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START) {
        /* Busy wait */
    }
}
