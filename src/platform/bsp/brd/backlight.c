#include "brd/backlight.h"
#include "engine/input.h"
#include "stm32h7xx_hal.h"

void bsp_backlight_init(void) {
    bsp_backlight_set(255);
}

void bsp_backlight_set(uint8_t value) {
    uint32_t ccr;
    if (value <= 1) {
        // CCR > period (1024): active-LOW output never goes HIGH
        // NPN BJT stays OFF → backlight truly dark
        ccr = 1025;
    } else {
        float val_f = (float)value / 255.0f;
        // Active-LOW PWM: polarity inverted so higher CCR = dimmer
        ccr = (uint32_t)(962.0f - (962.0f * val_f));
    }
    TIM15->CCR1 = ccr;
}
