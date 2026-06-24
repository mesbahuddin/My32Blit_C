/**
 * @file       leds.h
 * @brief      RGB Status LED Controller for 32Blit console
 * @details    Provides a high-level API to control the tri-color RGB status 
 *             LED on the board. The LEDs are driven via PWM using the `timers` 
 *             module, allowing for 8-bit per channel brightness control and 
 *             color mixing.
 *
 * @author     Antigravity
 * @date       2026-04-24
 */
#ifndef BSP_BRD_LEDS_H
#define BSP_BRD_LEDS_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Enumeration of available status LEDs.
 */
typedef enum {
    BSP_LED_RED   = 0,  /*!< Red LED channel */
    BSP_LED_GREEN = 1,  /*!< Green LED channel */
    BSP_LED_BLUE  = 2,  /*!< Blue LED channel */
    BSP_LED_COUNT       /*!< Total number of LED channels */
} bsp_led_t;

/**
 * @brief      Initialize the LED controller.
 * @details    Initializes internal state tracking and ensures all LEDs are 
 *             turned off by default upon boot.
 */
void bsp_leds_init(void);

/**
 * @brief      Set the brightness of a specific LED channel.
 * @details    Directly manipulates the underlying TIM3 Capture/Compare Register (CCR) 
 *             to adjust the PWM duty cycle for the requested LED.
 *
 * @param[in]  led   The LED channel to adjust (BSP_LED_RED, BSP_LED_GREEN, BSP_LED_BLUE).
 * @param[in]  value The desired brightness level from 0 (off) to 255 (full brightness).
 * 
 * @return     bool  `true` if the LED was successfully updated, `false` if an invalid LED was passed.
 */
bool bsp_led_set_brightness(bsp_led_t led, uint8_t value);

/**
 * @brief      Set all RGB LEDs simultaneously to create a mixed color.
 * @details    A convenience wrapper that calls `bsp_led_set_brightness` for all three 
 *             channels.
 *
 * @param[in]  r     Red channel brightness (0-255).
 * @param[in]  g     Green channel brightness (0-255).
 * @param[in]  b     Blue channel brightness (0-255).
 */
void bsp_led_set_rgb(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief      Turn on a specific LED channel to maximum brightness.
 * @details    Equivalent to calling `bsp_led_set_brightness(led, 255)`.
 *
 * @param[in]  led   The LED channel to turn on.
 * @return     bool  `true` if successful.
 */
bool bsp_led_set(bsp_led_t led);

/**
 * @brief      Turn off a specific LED channel.
 * @details    Equivalent to calling `bsp_led_set_brightness(led, 0)`.
 *
 * @param[in]  led   The LED channel to turn off.
 * @return     bool  `true` if successful.
 */
bool bsp_led_reset(bsp_led_t led);

/**
 * @brief      Toggle the state of a specific LED channel.
 * @details    If the LED currently has any brightness > 0, it will be turned off. 
 *             If it is off (brightness == 0), it will be turned on to full brightness.
 *
 * @param[in]  led   The LED channel to toggle.
 * @return     bool  `true` if successful.
 */
bool bsp_led_toggle(bsp_led_t led);

#ifdef __cplusplus
}
#endif

#endif /* BSP_BRD_LEDS_H */
