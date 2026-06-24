/**
 * @file       spi.c
 * @brief      SPI driver implementation
 */
#include "core/spi.h"
#include "error_handler.h"

SPI_HandleTypeDef hspi4;

void bsp_spi4_init(void)
{
    __HAL_RCC_SPI4_CLK_ENABLE();
    
    hspi4.Instance                       = SPI4;
    hspi4.Init.Mode                      = SPI_MODE_MASTER;
    hspi4.Init.Direction                 = SPI_DIRECTION_2LINES_TXONLY;
    hspi4.Init.DataSize                  = SPI_DATASIZE_8BIT;
    hspi4.Init.CLKPolarity               = SPI_POLARITY_LOW;
    hspi4.Init.CLKPhase                  = SPI_PHASE_1EDGE;
    hspi4.Init.NSS                       = SPI_NSS_SOFT;
    hspi4.Init.BaudRatePrescaler         = SPI_BAUDRATEPRESCALER_256;
    hspi4.Init.FirstBit                  = SPI_FIRSTBIT_MSB;
    hspi4.Init.TIMode                    = SPI_TIMODE_DISABLE;
    hspi4.Init.CRCCalculation            = SPI_CRCCALCULATION_DISABLE;
    hspi4.Init.CRCPolynomial             = 0x0;
    hspi4.Init.NSSPMode                  = SPI_NSS_PULSE_DISABLE;
    hspi4.Init.NSSPolarity               = SPI_NSS_POLARITY_LOW;
    hspi4.Init.FifoThreshold             = SPI_FIFO_THRESHOLD_02DATA;
    hspi4.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
    hspi4.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
    hspi4.Init.MasterSSIdleness          = SPI_MASTER_SS_IDLENESS_00CYCLE;
    hspi4.Init.MasterInterDataIdleness   = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
    hspi4.Init.MasterReceiverAutoSusp    = SPI_MASTER_RX_AUTOSUSP_DISABLE;
    hspi4.Init.MasterKeepIOState         = SPI_MASTER_KEEP_IO_STATE_DISABLE;
    hspi4.Init.IOSwap                    = SPI_IO_SWAP_DISABLE;

    if (HAL_SPI_Init(&hspi4) != HAL_OK)
    {
       Error_Handler();
    }
}

HAL_StatusTypeDef bsp_spi4_transmit(uint8_t *pData, uint16_t size, uint32_t timeout)
{
    return HAL_SPI_Transmit(&hspi4, pData, size, timeout);
}

SPI_HandleTypeDef hspi1;

void bsp_spi1_init(void)
{
    __HAL_RCC_SPI1_CLK_ENABLE();
    
    hspi1.Instance                       = SPI1;
    hspi1.Init.Mode                      = SPI_MODE_MASTER;
    hspi1.Init.Direction                 = SPI_DIRECTION_2LINES;
    hspi1.Init.DataSize                  = SPI_DATASIZE_8BIT;
    hspi1.Init.CLKPolarity               = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase                  = SPI_PHASE_1EDGE;
    hspi1.Init.NSS                       = SPI_NSS_SOFT;
    hspi1.Init.BaudRatePrescaler         = SPI_BAUDRATEPRESCALER_256; // Slow for init (< 400kHz)
    hspi1.Init.FirstBit                  = SPI_FIRSTBIT_MSB;
    hspi1.Init.TIMode                    = SPI_TIMODE_DISABLE;
    hspi1.Init.CRCCalculation            = SPI_CRCCALCULATION_DISABLE;
    hspi1.Init.CRCPolynomial             = 0x0;
    hspi1.Init.NSSPMode                  = SPI_NSS_PULSE_DISABLE;
    hspi1.Init.NSSPolarity               = SPI_NSS_POLARITY_LOW;
    hspi1.Init.FifoThreshold             = SPI_FIFO_THRESHOLD_16DATA;
    hspi1.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
    hspi1.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
    hspi1.Init.MasterSSIdleness          = SPI_MASTER_SS_IDLENESS_00CYCLE;
    hspi1.Init.MasterInterDataIdleness   = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
    hspi1.Init.MasterReceiverAutoSusp    = SPI_MASTER_RX_AUTOSUSP_DISABLE;
    hspi1.Init.MasterKeepIOState         = SPI_MASTER_KEEP_IO_STATE_DISABLE;
    hspi1.Init.IOSwap                    = SPI_IO_SWAP_DISABLE;

    if (HAL_SPI_Init(&hspi1) != HAL_OK)
    {
       Error_Handler();
    }
}

HAL_StatusTypeDef bsp_spi1_transmit(uint8_t *pData, uint16_t size, uint32_t timeout)
{
    return HAL_SPI_Transmit(&hspi1, pData, size, timeout);
}

HAL_StatusTypeDef bsp_spi1_receive(uint8_t *pData, uint16_t size, uint32_t timeout)
{
    return HAL_SPI_Receive(&hspi1, pData, size, timeout);
}

HAL_StatusTypeDef bsp_spi1_transmit_receive(uint8_t *pTxData, uint8_t *pRxData, uint16_t size, uint32_t timeout)
{
    return HAL_SPI_TransmitReceive(&hspi1, pTxData, pRxData, size, timeout);
}
