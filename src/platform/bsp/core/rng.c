#include "core/rng.h"
#include "stm32h7xx_hal.h"

RNG_HandleTypeDef hrng;

void bsp_rng_init(void) {
    hrng.Instance = RNG;
    hrng.Init.ClockErrorDetection = RNG_CED_ENABLE;
    if (HAL_RNG_Init(&hrng) != HAL_OK) {
        // Initialization Error
    }
}

void HAL_RNG_MspInit(RNG_HandleTypeDef* rngHandle) {
    if (rngHandle->Instance == RNG) {
        __HAL_RCC_RNG_CLK_ENABLE();
    }
}

void HAL_RNG_MspDeInit(RNG_HandleTypeDef* rngHandle) {
    if (rngHandle->Instance == RNG) {
        __HAL_RCC_RNG_CLK_DISABLE();
    }
}

uint32_t bsp_rng_get(void) {
    uint32_t random = 0;
    if (HAL_RNG_GenerateRandomNumber(&hrng, &random) != HAL_OK) {
        return 0; // Fallback or handle error
    }
    return random;
}
