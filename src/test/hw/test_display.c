/**
 * @file       test_display.c
 * @brief      Display test suite implementation
 */
#include "test_display.h"
#include "brd/display.h"
#include "brd/backlight.h"
#include "stm32h7xx_hal.h"
#include "logger/logger.h"

#define TEST_TAG "TEST_DISP"

void test_display_color_bars(void)
{
    LOG_INFO(TEST_TAG, "Showing Color Bars...");
    uint16_t *fb = (uint16_t *)bsp_display_get_framebuffer();
    
    /* 320 / 5 = 64 pixels per bar */
    uint16_t colors[] = {
        0xF800, /* Red */
        0x07E0, /* Green */
        0x001F, /* Blue */
        0xFFFF, /* White */
        0x0000  /* Black */
    };

    for (int y = 0; y < 240; y++) {
        for (int x = 0; x < 320; x++) {
            fb[y * 320 + x] = colors[x / 64];
        }
    }

    bsp_display_flip();
    HAL_Delay(2000);
}

void test_display_fill_cycle(void)
{
    LOG_INFO(TEST_TAG, "Cycling Solid Fills...");
    
    uint16_t test_colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    const char* names[] = {"RED", "GREEN", "BLUE", "WHITE"};

    for (int i = 0; i < 4; i++) {
        LOG_INFO(TEST_TAG, "  Fill %s", names[i]);
        bsp_display_clear(test_colors[i]);
        bsp_display_flip();
        HAL_Delay(1000);
    }
}

void test_display_run_all(void)
{
    LOG_INFO(TEST_TAG, "=== STARTING DISPLAY PIPELINE TESTS ===");
    
    /* Ensure backlight is on so we can see the results */
    bsp_backlight_set(255);
    
    test_display_color_bars();
    test_display_fill_cycle();

    LOG_INFO(TEST_TAG, "=== DISPLAY TESTS COMPLETE ===");
}
