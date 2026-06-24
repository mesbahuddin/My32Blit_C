/**
 * @file       leds.c
 * @brief      RGB Status LED Controller Implementation
 * @details    Maps abstract LED operations to direct manipulations of the TIM3 
 *             PWM Capture/Compare Registers (CCR). It maintains a local state 
 *             array to allow for non-destructive toggle operations.
 *
 * @author     Antigravity
 * @date       2026-04-24
 */
#include "brd/leds.h"
#include "stm32h7xx_hal.h"

/** 
 * @brief Total timer period for TIM3 
 * @note This must match the `htim3.Init.Period` configured in `timers.c`
 */
#define PWM_PERIOD 10000.0f

/** 
 * @brief Multiplier used to scale 8-bit (0-255) brightness inputs to the PWM period 
 */
#define PWM_MULTI  (PWM_PERIOD / 255.0f)

/** 
 * @brief Internal array keeping track of the current brightness state (0-255) of each LED channel.
 *        Used primarily to determine the current state during a `toggle` operation.
 */
static uint8_t led_state[BSP_LED_COUNT] = {0};

void
bsp_leds_init(void)
{
    /* Ensure all LEDs are initialized to off */
    bsp_led_set_rgb(0, 0, 0);
}

bool
bsp_led_set_brightness(bsp_led_t led, uint8_t value)
{
    if (led >= BSP_LED_COUNT)
    {
        return false;
    }

    /* Scale the 8-bit input to the 14-bit (10000) timer resolution */
    uint32_t ccr_value = (uint32_t)((float)value * PWM_MULTI);

    switch (led)
    {
        case BSP_LED_RED:
            /* Red LED is driven by TIM3 Channel 4 on PC9 */
            TIM3->CCR4 = ccr_value; 
            break;
        case BSP_LED_GREEN:
            /* Green LED is driven by TIM3 Channel 3 on PC8 */
            TIM3->CCR3 = ccr_value; 
            break;
        case BSP_LED_BLUE:
            /* Blue LED is driven by TIM3 Channel 2 on PB5 */
            TIM3->CCR2 = ccr_value; 
            break;
        default:
            return false;
    }

    /* Cache the state for toggle operations */
    led_state[led] = value;
    return true;
}

void
bsp_led_set_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    bsp_led_set_brightness(BSP_LED_RED, r);
    bsp_led_set_brightness(BSP_LED_GREEN, g);
    bsp_led_set_brightness(BSP_LED_BLUE, b);
}

bool
bsp_led_set(bsp_led_t led)
{
    return bsp_led_set_brightness(led, 255);
}

bool
bsp_led_reset(bsp_led_t led)
{
    return bsp_led_set_brightness(led, 0);
}

bool
bsp_led_toggle(bsp_led_t led)
{
    if (led >= BSP_LED_COUNT)
    {
        return false;
    }

    /* If it has any brightness > 0, consider it ON and turn it off. Otherwise, turn it fully ON. */
    if (led_state[led] > 0)
    {
        return bsp_led_reset(led);
    }
    else
    {
        return bsp_led_set(led);
    }
}
