/**
 * @file       dma.h
 * @brief      DMA Controller initialization for the 32blit BSP
 */
#ifndef BSP_CORE_DMA_H
#define BSP_CORE_DMA_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Initialize DMA controller clocks and NVIC priorities
 * @details Enables DMA1 and DMA2 clocks. Configures interrupt priorities
 *          for DMA1 Stream 0 (ADC1), Stream 1 (ADC3), and Stream 2 (Audio DAC).
 */
void bsp_dma_init(void);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CORE_DMA_H */
