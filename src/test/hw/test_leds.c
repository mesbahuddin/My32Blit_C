/**
 * @file       test_leds.c
 * @brief      Implementation of the comprehensive on-device visual LED test suite
 */

#include "test_leds.h"
#include "brd/leds.h"
#include "brd/backlight.h"
#include "stm32h7xx_hal.h"
#include "logger/logger.h"

#define TEST_TAG "TEST_LEDS"

void test_leds_basic_colors(void)
{
    LOG_INFO(TEST_TAG, "Testing Basic Colors...");
    
    bsp_led_set_rgb(0, 0, 0); // Turn all off

    LOG_INFO(TEST_TAG, "  RED ON");
    bsp_led_set(BSP_LED_RED);
    HAL_Delay(1000);
    bsp_led_reset(BSP_LED_RED);

    LOG_INFO(TEST_TAG, "  GREEN ON");
    bsp_led_set(BSP_LED_GREEN);
    HAL_Delay(1000);
    bsp_led_reset(BSP_LED_GREEN);

    LOG_INFO(TEST_TAG, "  BLUE ON");
    bsp_led_set(BSP_LED_BLUE);
    HAL_Delay(1000);
    bsp_led_reset(BSP_LED_BLUE);
}

void test_leds_toggle_speed(void)
{
    LOG_INFO(TEST_TAG, "Testing Toggle Speed...");
    
    bsp_led_set_rgb(0, 0, 0); // Turn all off

    for (int i = 0; i < 10; i++)
    {
        bsp_led_toggle(BSP_LED_RED);
        HAL_Delay(100);
    }
    bsp_led_reset(BSP_LED_RED);

    for (int i = 0; i < 10; i++)
    {
        bsp_led_toggle(BSP_LED_GREEN);
        HAL_Delay(100);
    }
    bsp_led_reset(BSP_LED_GREEN);

    for (int i = 0; i < 10; i++)
    {
        bsp_led_toggle(BSP_LED_BLUE);
        HAL_Delay(100);
    }
    bsp_led_reset(BSP_LED_BLUE);
}

void test_leds_fade(void)
{
    LOG_INFO(TEST_TAG, "Testing PWM Fading...");

    // Fade Red In and Out
    for (int i = 0; i <= 255; i += 5)
    {
        bsp_led_set_brightness(BSP_LED_RED, i);
        HAL_Delay(20);
    }
    for (int i = 255; i >= 0; i -= 5)
    {
        bsp_led_set_brightness(BSP_LED_RED, i);
        HAL_Delay(20);
    }
    bsp_led_reset(BSP_LED_RED);

    // Fade Green In and Out
    for (int i = 0; i <= 255; i += 5)
    {
        bsp_led_set_brightness(BSP_LED_GREEN, i);
        HAL_Delay(20);
    }
    for (int i = 255; i >= 0; i -= 5)
    {
        bsp_led_set_brightness(BSP_LED_GREEN, i);
        HAL_Delay(20);
    }
    bsp_led_reset(BSP_LED_GREEN);

    // Fade Blue In and Out
    for (int i = 0; i <= 255; i += 5)
    {
        bsp_led_set_brightness(BSP_LED_BLUE, i);
        HAL_Delay(20);
    }
    for (int i = 255; i >= 0; i -= 5)
    {
        bsp_led_set_brightness(BSP_LED_BLUE, i);
        HAL_Delay(20);
    }
    bsp_led_reset(BSP_LED_BLUE);
}

void test_leds_rgb_mix(void)
{
    LOG_INFO(TEST_TAG, "Testing RGB Color Mixing...");

    LOG_INFO(TEST_TAG, "  YELLOW (Red + Green)");
    bsp_led_set_rgb(255, 255, 0);
    HAL_Delay(1500);

    LOG_INFO(TEST_TAG, "  CYAN (Green + Blue)");
    bsp_led_set_rgb(0, 255, 255);
    HAL_Delay(1500);

    LOG_INFO(TEST_TAG, "  MAGENTA (Red + Blue)");
    bsp_led_set_rgb(255, 0, 255);
    HAL_Delay(1500);

    LOG_INFO(TEST_TAG, "  WHITE (Red + Green + Blue)");
    bsp_led_set_rgb(255, 255, 255);
    HAL_Delay(1500);

    bsp_led_set_rgb(0, 0, 0); // Turn all off
}

void test_backlight_fade(void)
{
    LOG_INFO(TEST_TAG, "Testing Backlight Fading...");

    // Fade Out
    for (int i = 255; i >= 0; i -= 5)
    {
        bsp_backlight_set(i);
        HAL_Delay(20);
    }
    // Fade In
    for (int i = 0; i <= 255; i += 5)
    {
        bsp_backlight_set(i);
        HAL_Delay(20);
    }
    bsp_backlight_set(255); // Ensure it's fully on
}

void test_leds_run_all(void)
{
    LOG_INFO(TEST_TAG, "=== STARTING COMPREHENSIVE LED TESTS ===");
    
    test_leds_basic_colors();
    test_leds_toggle_speed();
    test_leds_fade();
    test_backlight_fade();
    test_leds_rgb_mix();

    LOG_INFO(TEST_TAG, "=== LED TESTS COMPLETE ===");
}
