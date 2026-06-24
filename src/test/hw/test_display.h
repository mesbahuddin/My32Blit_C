/**
 * @file       test_display.h
 * @brief      Visual test suite for the LCD display pipeline
 */
#ifndef TEST_DISPLAY_H
#define TEST_DISPLAY_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run all display tests sequentially
 */
void test_display_run_all(void);

/**
 * @brief Show vertical color bars on the display
 */
void test_display_color_bars(void);

/**
 * @brief Cycle through solid color fills (RGBW)
 */
void test_display_fill_cycle(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_DISPLAY_H */
