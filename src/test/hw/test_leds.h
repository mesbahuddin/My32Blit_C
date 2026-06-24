/**
 * @file       test_leds.h
 * @brief      Comprehensive on-device visual test suite for RGB LEDs
 */
#ifndef TEST_LEDS_H
#define TEST_LEDS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run all LED tests sequentially
 * @details This function is blocking and takes several seconds to complete.
 *          It tests basic colors, toggling, fading, and color mixing.
 */
void test_leds_run_all(void);

/**
 * @brief Test basic Red, Green, Blue colors at full brightness
 */
void test_leds_basic_colors(void);

/**
 * @brief Test the toggle functionality of the LEDs
 */
void test_leds_toggle_speed(void);

/**
 * @brief Test smooth PWM fading for each color
 */
void test_leds_fade(void);

/**
 * @brief Test RGB color mixing (e.g., Cyan, Magenta, Yellow, White)
 */
void test_leds_rgb_mix(void);

/**
 * @brief Test LCD Backlight PWM fading
 */
void test_backlight_fade(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_LEDS_H */
