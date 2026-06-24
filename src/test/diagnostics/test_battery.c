#include "engine/engine.h"
#include "engine/app.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/text.h"
#include "engine/graphics/primitive.h"
#include "brd/bq24295.h"
#include "core/adc.h"
#include "logger/logger.h"
#include <stdio.h>

static uint32_t _last_log = 0;

static void test_battery_init(void) {
    _last_log = HAL_GetTick();
    LOG_INFO("BATTERY", "=== Battery Test App ===");
}

static void test_battery_update(uint32_t time) {
    (void)time;
    if (HAL_GetTick() - _last_log < 1000) return;
    _last_log = HAL_GetTick();

    uint16_t jstk_x = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t jstk_y = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);
    uint16_t bat_raw = bsp_adc_read_raw(ADC_CHANNEL_BATTERY);
    float volt = (float)bat_raw / 65535.0f * 6.6f;
    uint32_t volt_mv = (uint32_t)(volt * 1000.0f);
    uint8_t pct = bsp_battery_get_percentage();

    LOG_INFO("BATTERY", "jstk_x=%d jstk_y=%d bat_raw=%d volt=%lumV pct=%lu%%",
        jstk_x, jstk_y, bat_raw, (unsigned long)volt_mv, (unsigned long)pct);
}

static void test_battery_render(uint32_t time) {
    (void)time;
    blit_fb.pen = (blit_pen_t){20, 20, 28, 255};
    blit_surface_clear(&blit_fb);
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "Battery Test - Check UART", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);
}

blit_app_t app_test_battery = {
    .name = "Battery Test",
    .init = test_battery_init,
    .update = test_battery_update,
    .render = test_battery_render
};
