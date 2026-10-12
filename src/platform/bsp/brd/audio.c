/**
 * @file    audio.c
 * @brief   Audio BSP using TIM6 interrupt-driven DAC output (no DMA).
 * @details Matches the reference 32blit-sdk pattern: TIM6 fires at ~22050 Hz,
 *          the ISR writes directly to DHR12R2. No DMA, no cache issues.
 */

#include "brd/audio.h"
#include "bsp_config.h"
#include "engine/audio/audio.h"
#include "stm32h7xx_hal.h"
#include "logger/logger.h"

DAC_HandleTypeDef hdac1;
TIM_HandleTypeDef htim6;
static bool audio_enabled = true;

/**
 * @brief TIM6 interrupt handler — called at ~22050 Hz.
 * @details Writes one audio sample directly to DAC DHR12R2 register.
 *          Matches reference SDK: 32blit-stm32/Src/sound.cpp
 */
void TIM6_DAC_IRQHandler(void) {
    if (__HAL_TIM_GET_FLAG(&htim6, TIM_FLAG_UPDATE) != RESET) {
        if (__HAL_TIM_GET_IT_SOURCE(&htim6, TIM_IT_UPDATE) != RESET) {
            __HAL_TIM_CLEAR_IT(&htim6, TIM_IT_UPDATE);

            /* Dynamic amp control — save power when no audio playing */
            static bool was_amp_enabled = true;
            bool enable_amp = audio_enabled && blit_is_audio_playing();

            if (enable_amp != was_amp_enabled) {
                HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin,
                                  enable_amp ? GPIO_PIN_SET : GPIO_PIN_RESET);
                was_amp_enabled = enable_amp;
            }

            /* Write audio sample directly to DAC (12-bit right-aligned) */
            hdac1.Instance->DHR12R2 = audio_enabled ? blit_get_audio_frame() >> 4 : 0x800;
        }
    }
}

void bsp_audio_init(void) {
    HAL_StatusTypeDef ret;

    /* 1. Enable Clocks */
    __HAL_RCC_DAC12_CLK_ENABLE();
    __HAL_RCC_TIM6_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* 2. DAC Pin (PA5) — analog mode */
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* 3. Amp Shutdown (PC13) — initially OFF */
    GPIO_InitStruct.Pin = AMP_SHUTDOWN_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(AMP_SHUTDOWN_GPIO_Port, &GPIO_InitStruct);
    HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin, GPIO_PIN_RESET);

    /* 4. Timer 6 — 22050 Hz
     *    APB1 timer clock = 240 MHz
     *    240,000,000 / ((310+1) * (34+1)) = ~22,050 Hz
     */
    htim6.Instance = TIM6;
    htim6.Init.Prescaler = 310;
    htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim6.Init.Period = 34;
    htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    ret = HAL_TIM_Base_Init(&htim6);
    LOG_INFO("AUDIO", "TIM6 init: %d", ret);

    TIM_MasterConfigTypeDef sMasterConfig = {0};
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig);

    /* 5. DAC1 Channel 2 — software trigger (ISR writes register directly) */
    hdac1.Instance = DAC1;
    HAL_DAC_Init(&hdac1);

    DAC_ChannelConfTypeDef sConfig = {0};
    sConfig.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
    sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
    /* b51: output buffer ON (matches the reference 32blit-stm32 sound.cpp).
     * With the buffer disabled the DAC output impedance is ~10-15K and the
     * amp's input loading warps the waveform (distortion/attenuation). */
    sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
    sConfig.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_DISABLE;
    sConfig.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
    ret = HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_2);
    LOG_INFO("AUDIO", "DAC config: %d", ret);

    HAL_DAC_Start(&hdac1, DAC_CHANNEL_2);

    /* 6. Initialize audio engine */
    blit_audio_init();

    /* 7. Start TIM6 interrupt */
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
    HAL_TIM_Base_Start_IT(&htim6);
    LOG_INFO("AUDIO", "TIM6 started — interrupt-driven DAC mode");

    /* 8. Enable amp */
    HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin, GPIO_PIN_SET);
    LOG_INFO("AUDIO", "Amp ON — TIM6-driven DAC mode");

    /* 9. Self-test: 440Hz triangle beep */
    blit_channels[0].waveforms = BLIT_WAVEFORM_TRIANGLE;
    blit_channels[0].frequency = 440;
    blit_channels[0].volume = 0xFFFF;
    blit_channels[0].attack_ms = 10;
    blit_channels[0].decay_ms = 300;
    blit_channels[0].sustain = 0;
    blit_channels[0].release_ms = 50;
    blit_audio_channel_trigger_attack(&blit_channels[0]);
}

void bsp_audio_set_enabled(bool enabled) {
    audio_enabled = enabled;
    if (enabled) {
        HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(AMP_SHUTDOWN_GPIO_Port, AMP_SHUTDOWN_Pin, GPIO_PIN_RESET);
    }
}

bool bsp_audio_is_enabled(void) {
    return audio_enabled;
}

