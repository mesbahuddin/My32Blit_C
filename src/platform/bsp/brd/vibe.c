#include "brd/vibe.h"
#include "stm32h7xx_hal.h"

extern TIM_HandleTypeDef htim4;

void bsp_vibe_init(void) {
    // TIM4 is already initialized in bsp_timers_init
}

void bsp_vibe_set(uint8_t intensity) {
    // Doc-spec: scale to 0-2000 (20% duty cycle cap)
    uint32_t pulse = (intensity * 2000) / 255;
    __HAL_TIM_SET_COMPARE(&htim4, TIM_CHANNEL_1, pulse);
}
