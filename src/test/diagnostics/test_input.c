#include "engine/app.h"
#include "engine/input.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/app_manager.h"
#include "logger/logger.h"
#include "engine/audio/audio.h"
#include <stdio.h>

#define TAG "INPUT_TEST"

static void init(void) {
    blit_vibration = 0.0f;
    blit_backlight = 0.8f;
    blit_audio_set_volume(0.5f);
    blit_LED.r = 0; blit_LED.g = 0; blit_LED.b = 0;
    LOG_INFO(TAG, "Input Test App Initialized");
}

static void update(uint32_t time) {
    (void)time;

    // 1. Backlight Control (D-pad Up/Down)
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_UP) {
        blit_backlight += 0.1f;
        if (blit_backlight > 1.0f) blit_backlight = 1.0f;
        LOG_INFO(TAG, "Backlight: %.2f", blit_backlight);
    }
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_DOWN) {
        blit_backlight -= 0.1f;
        if (blit_backlight < 0.1f) blit_backlight = 0.1f; // Minimum 10% brightness floor
        LOG_INFO(TAG, "Backlight: %.2f", blit_backlight);
    }

    // 2. LED Control (A/B/X/Y)
    blit_LED.r = (blit_buttons.state & BLIT_BUTTON_A) ? 255 : 0;
    blit_LED.g = (blit_buttons.state & BLIT_BUTTON_B) ? 255 : 0;
    blit_LED.b = (blit_buttons.state & BLIT_BUTTON_X) ? 255 : 0;

    // 3. Vibration Test (Disabled for audio testing)
    blit_vibration = 0.0f;

    // 4. Audio Feedback (Tone on every button press)
    if (blit_buttons.pressed) {
        LOG_INFO(TAG, "Buttons Pressed: %04lX", (unsigned long)blit_buttons.pressed);
        
        // Trigger a loud, clean beep on Channel 0
        blit_channels[0].waveforms = BLIT_WAVEFORM_TRIANGLE | BLIT_WAVEFORM_SINE;
        blit_channels[0].frequency = 440; // A4
        blit_channels[0].volume = 0xFFFF;  // Max channel volume
        blit_channels[0].attack_ms = 5;
        blit_channels[0].decay_ms = 200;   // 0.2s beep
        blit_channels[0].sustain = 0;      // Zero sustain = Beep ends after decay
        blit_channels[0].release_ms = 50;
        
        blit_audio_channel_trigger_attack(&blit_channels[0]);
    }
}

static void draw_button(const char *label, uint32_t button, int x, int y) {
    bool pressed = (blit_buttons.state & button) != 0;
    blit_fb.pen = pressed ? (blit_pen_t){0, 255, 0, 255} : (blit_pen_t){100, 100, 100, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(x, y, 40, 20));
    
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, label, &blit_minimal_font, blit_point_init(x + 5, y + 6), true, BLIT_ALIGN_LEFT);
}

static void render(uint32_t time) {
    (void)time;
    
    // Clear screen
    blit_fb.pen = (blit_pen_t){10, 10, 30, 255};
    blit_surface_clear(&blit_fb);

    // Title
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "INPUT & HARDWARE TEST", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    // 1. Buttons
    draw_button("UP",    BLIT_BUTTON_DPAD_UP,    50, 40);
    draw_button("LEFT",  BLIT_BUTTON_DPAD_LEFT,  10, 70);
    draw_button("RIGHT", BLIT_BUTTON_DPAD_RIGHT, 90, 70);
    draw_button("DOWN",  BLIT_BUTTON_DPAD_DOWN,  50, 100);

    draw_button("A", BLIT_BUTTON_A, 240, 70);
    draw_button("B", BLIT_BUTTON_B, 200, 100);
    draw_button("X", BLIT_BUTTON_X, 200, 40);
    draw_button("Y", BLIT_BUTTON_Y, 160, 70);

    draw_button("MENU", BLIT_BUTTON_MENU, 110, 140);
    draw_button("HOME", BLIT_BUTTON_HOME, 110, 170);

    // 2. Joystick
    blit_fb.pen = (blit_pen_t){50, 50, 50, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(140, 140, 60, 60));
    blit_fb.pen = (blit_pen_t){80, 80, 80, 255};
    blit_surface_line(&blit_fb, blit_point_init(140, 170), blit_point_init(200, 170));
    blit_surface_line(&blit_fb, blit_point_init(170, 140), blit_point_init(170, 200));
    
    int jx = 170 + (int)(blit_joystick.x * 25.0f);
    int jy = 170 + (int)(blit_joystick.y * 25.0f);
    blit_fb.pen = (blit_pen_t){255, 0, 0, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(jx - 2, jy - 2, 5, 5));

    // 3. Tilt (Visualizer)
    blit_fb.pen = (blit_pen_t){50, 50, 50, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(10, 140, 60, 60));
    
    int tx = 40 + (int)(blit_tilt.x * 25.0f);
    int ty = 170 + (int)(blit_tilt.y * 25.0f);
    blit_fb.pen = (blit_pen_t){0, 255, 255, 255};
    blit_surface_line(&blit_fb, blit_point_init(40, 170), blit_point_init(tx, ty));
    blit_surface_fill_rect(&blit_fb, blit_rect_init(tx - 2, ty - 2, 5, 5));
    
    // Z-axis as a bar
    int zb = 170 - (int)(blit_tilt.z * 25.0f);
    blit_fb.pen = (blit_pen_t){255, 255, 0, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(75, zb, 5, 5));

    // 4. Status Information
    char buf[64];
    blit_fb.pen = (blit_pen_t){255, 255, 0, 255}; // Yellow for visibility
    
    // Convert float to int safely to avoid nano.specs sprintf %f issue
    uint32_t bat_mv = (uint32_t)(blit_battery_voltage * 1000.0f);
    sprintf(buf, "Bat: %lu.%02luV", bat_mv / 1000, (bat_mv % 1000) / 10);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 210), true, BLIT_ALIGN_LEFT);
    
    uint32_t bl_pct = (uint32_t)(blit_backlight * 100.0f);
    sprintf(buf, "LCD Bright: %lu%%", bl_pct);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 225), true, BLIT_ALIGN_LEFT);

    sprintf(buf, "FPS: %lu", (unsigned long)blit_app_manager_get_fps());
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(250, 10), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_input = {
    .name = "Input Test",
    .init = init,
    .update = update,
    .render = render
};
