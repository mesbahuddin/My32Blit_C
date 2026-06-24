/**
 * @file       ltdc.c
 * @brief      LTDC driver implementation
 */
#include "core/ltdc.h"
#include "error_handler.h"

LTDC_HandleTypeDef hltdc;

void bsp_ltdc_init(uint32_t fb_address)
{
    LTDC_LayerCfgTypeDef pLayerCfg = {0};

    hltdc.Instance = LTDC;
    hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
    hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
    hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
    hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IIPC;
    hltdc.Init.HorizontalSync = 3;
    hltdc.Init.VerticalSync = 3;
    hltdc.Init.AccumulatedHBP = 46;
    hltdc.Init.AccumulatedVBP = 15;
    hltdc.Init.AccumulatedActiveW = 366;
    hltdc.Init.AccumulatedActiveH = 255;
    hltdc.Init.TotalWidth = 374;
    hltdc.Init.TotalHeigh = 257;
    hltdc.Init.Backcolor.Blue = 0;
    hltdc.Init.Backcolor.Green = 0;
    hltdc.Init.Backcolor.Red = 0;

    pLayerCfg.WindowX0 = 0;
    pLayerCfg.WindowX1 = 320;
    pLayerCfg.WindowY0 = 0;
    pLayerCfg.WindowY1 = 240;
    pLayerCfg.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
    pLayerCfg.Alpha = 255;
    pLayerCfg.Alpha0 = 225;
    pLayerCfg.BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA;
    pLayerCfg.BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA;
    pLayerCfg.FBStartAdress = fb_address;
    pLayerCfg.ImageWidth = 320;
    pLayerCfg.ImageHeight = 240;
    pLayerCfg.Backcolor.Blue = 0;
    pLayerCfg.Backcolor.Green = 0;
    pLayerCfg.Backcolor.Red = 0;

    /* VSync line event programmed by display.c enable_vblank_interrupt() */
    /* Enable transfer error and FIFO underrun interrupts */
    LTDC->IER = LTDC_IT_TE | LTDC_IT_FU;

    if (HAL_LTDC_Init(&hltdc) != HAL_OK) {
        Error_Handler();
    }

    if (HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, 0) != HAL_OK) {
        Error_Handler();
    }
}
