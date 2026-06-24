/**
 * @file       dma.c
 * @brief      DMA Controller initialization implementation
 */
#include "core/dma.h"

void bsp_dma_init(void)
{
    /* DMA controller clock enable */
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();

    /* DMA interrupt init */
    /* DMA1_Stream0_IRQn interrupt configuration (ADC1) */
    HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 4, 4);
    HAL_NVIC_EnableIRQ(DMA1_Stream0_IRQn);
    
    /* DMA1_Stream1_IRQn interrupt configuration (ADC3) */
    HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 4, 4);
    HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);

    /* DMA1_Stream2_IRQn interrupt configuration (Audio) */
    HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn);
}
