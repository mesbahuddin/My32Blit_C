#include "core/adc.h"
#include "bsp_config.h"

ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc3;
DMA_HandleTypeDef hdma_adc1;
DMA_HandleTypeDef hdma_adc3;

#define ADC_BUFFER_SIZE 32
__attribute__((section(".dma_data"))) ALIGN_32BYTES(static __IO uint16_t adc1data[ADC_BUFFER_SIZE]);

static void MX_ADC1_Init(void) {
    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV8;
    hadc1.Init.Resolution = ADC_RESOLUTION_16B;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    hadc1.Init.LowPowerAutoWait = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DR;
    hadc1.Init.Overrun = ADC_OVR_DATA_PRESERVED;
    hadc1.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
    
    // Disable hardware oversampling for simple polled reads
    hadc1.Init.OversamplingMode = DISABLE;
    hadc1.Init.Oversampling.Ratio = 256;
    hadc1.Init.Oversampling.RightBitShift = ADC_RIGHTBITSHIFT_8;
    hadc1.Init.Oversampling.TriggeredMode = ADC_TRIGGEREDMODE_SINGLE_TRIGGER;
    hadc1.Init.Oversampling.OversamplingStopReset = ADC_REGOVERSAMPLING_CONTINUED_MODE;
    
    HAL_ADC_Init(&hadc1);
}

void HAL_ADC_MspInit(ADC_HandleTypeDef *adcHandle) {
    if (adcHandle->Instance == ADC1) {
        __HAL_RCC_ADC12_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        
        // No DMA needed for polled single-conversion mode
    } else if (adcHandle->Instance == ADC3) {
        __HAL_RCC_ADC3_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        SYSCFG->PMCR |= SYSCFG_PMCR_PC2SO | SYSCFG_PMCR_PC3SO;
    }
}

void bsp_adc_init(void) {
    MX_ADC1_Init();
    
    // Calibrate ADC1 for offsets before using it
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED);

    // Hard reset ADC3 via RCC reset controller to clear all internal state
    __HAL_RCC_ADC3_CLK_ENABLE();
    __HAL_RCC_ADC3_FORCE_RESET();
    __HAL_RCC_ADC3_RELEASE_RESET();

    // Initialize ADC3 as simple polled converter
    hadc3.Instance = ADC3;
    hadc3.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV8;
    hadc3.Init.Resolution = ADC_RESOLUTION_16B;
    hadc3.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc3.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    hadc3.Init.LowPowerAutoWait = DISABLE;
    hadc3.Init.ContinuousConvMode = DISABLE;
    hadc3.Init.NbrOfConversion = 1;
    hadc3.Init.DiscontinuousConvMode = DISABLE;
    hadc3.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc3.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc3.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DR;
    hadc3.Init.Overrun = ADC_OVR_DATA_PRESERVED;
    hadc3.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
    hadc3.Init.OversamplingMode = DISABLE;
    hadc3.State = HAL_ADC_STATE_RESET;   // Force-state reset before Init
    HAL_ADC_Init(&hadc3);
}

// Helper to do a clean polled read on ADC1
uint16_t bsp_adc1_read_channel(uint32_t channel) {
    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel = channel;
    ch.Rank = ADC_REGULAR_RANK_1;
    ch.SamplingTime = ADC_SAMPLETIME_810CYCLES_5; // Large sampling time filters high-frequency noise
    ch.SingleDiff = ADC_SINGLE_ENDED;
    ch.OffsetNumber = ADC_OFFSET_NONE;
    ch.Offset = 0;
    
    HAL_ADC_ConfigChannel(&hadc1, &ch);

    if (HAL_ADC_Start(&hadc1) != HAL_OK) return 0;

    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return 0;
    }
    
    uint16_t val = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return val;
}

// Polled read of ADC3 channel 1 - uses HAL, should work after RCC reset
uint16_t bsp_adc3_read_battery(void) {
    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel = ADC_CHANNEL_1;
    ch.Rank = ADC_REGULAR_RANK_1;
    ch.SamplingTime = ADC_SAMPLETIME_810CYCLES_5;
    ch.SingleDiff = ADC_SINGLE_ENDED;
    ch.OffsetNumber = ADC_OFFSET_NONE;
    ch.Offset = 0;
    HAL_ADC_ConfigChannel(&hadc3, &ch);

    HAL_StatusTypeDef s = HAL_ADC_Start(&hadc3);
    if (s != HAL_OK) return 0;

    HAL_ADC_PollForConversion(&hadc3, 10);
    uint16_t val = HAL_ADC_GetValue(&hadc3);
    HAL_ADC_Stop(&hadc3);
    return val;
}

uint16_t bsp_adc_read_raw(bsp_adc_channel_t ch) {
    switch(ch) {
        case ADC_CHANNEL_JOYSTICK_X: return bsp_adc1_read_channel(ADC_CHANNEL_4);
        case ADC_CHANNEL_JOYSTICK_Y: return bsp_adc1_read_channel(ADC_CHANNEL_10);
        case ADC_CHANNEL_BATTERY:   return bsp_adc3_read_battery();
        default: return 0;
    }
}

float bsp_adc_read_normalized(bsp_adc_channel_t ch) {
    return (float)bsp_adc_read_raw(ch) / 65535.0f;
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef* hadc) {
    if(hadc->Instance == ADC1) {
        SCB_InvalidateDCache_by_Addr((uint32_t *) &adc1data[0], ADC_BUFFER_SIZE);
    }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
    if(hadc->Instance == ADC1) {
        SCB_InvalidateDCache_by_Addr((uint32_t *) &adc1data[ADC_BUFFER_SIZE / 2], ADC_BUFFER_SIZE / 2);
    }
}
