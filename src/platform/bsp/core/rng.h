#ifndef BSP_CORE_RNG_H
#define BSP_CORE_RNG_H

#include "stm32h7xx_hal.h"

extern RNG_HandleTypeDef hrng;

void bsp_rng_init(void);
uint32_t bsp_rng_get(void);

#endif // BSP_CORE_RNG_H
