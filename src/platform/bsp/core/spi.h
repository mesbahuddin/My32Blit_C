/**
 * @file       spi.h
 * @brief      SPI driver for the 32blit BSP (SPI4 for Display)
 */
#ifndef BSP_CORE_SPI_H
#define BSP_CORE_SPI_H

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

extern SPI_HandleTypeDef hspi4;
extern SPI_HandleTypeDef hspi1;

/**
 * @brief  Initialize SPI4 for the LCD display controller
 * @details Configured as Master, TX-only, 8-bit, BaudRate Prescaler 256.
 */
void bsp_spi4_init(void);
void bsp_spi1_init(void);

/**
 * @brief  Transmit data over SPI4 (blocking)
 * @param  pData   Pointer to data buffer
 * @param  size    Number of bytes to send
 * @param  timeout Timeout in ms
 * @return HAL_StatusTypeDef
 */
HAL_StatusTypeDef bsp_spi4_transmit(uint8_t *pData, uint16_t size, uint32_t timeout);
HAL_StatusTypeDef bsp_spi1_transmit(uint8_t *pData, uint16_t size, uint32_t timeout);
HAL_StatusTypeDef bsp_spi1_receive(uint8_t *pData, uint16_t size, uint32_t timeout);
HAL_StatusTypeDef bsp_spi1_transmit_receive(uint8_t *pTxData, uint8_t *pRxData, uint16_t size, uint32_t timeout);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CORE_SPI_H */
