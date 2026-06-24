#include "engine/app.h"
#include "engine/input.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/audio/audio.h"
#include "logger/logger.h"
#include <stdio.h>

#define TAG "AUDIO_LAB"

static uint8_t current_waveform = 0;
static const uint8_t waveforms[] = {
    BLIT_WAVEFORM_SINE,
    BLIT_WAVEFORM_TRIANGLE,
    BLIT_WAVEFORM_SAW,
    BLIT_WAVEFORM_SQUARE,
    BLIT_WAVEFORM_NOISE
};
static const char *waveform_names[] = {
    "SINE", "TRIANGLE", "SAW", "SQUARE", "NOISE"
};

static void init(void) {
    blit_audio_set_volume(0.6f);
    current_waveform = 1; // Start with Triangle
    LOG_INFO(TAG, "Audio Laboratory Initialized");
}

static void trigger_note(uint16_t freq) {
    blit_channels[0].waveforms = waveforms[current_waveform];
    blit_channels[0].frequency = freq;
    blit_channels[0].volume = 0xFFFF;
    blit_channels[0].attack_ms = 20;
    blit_channels[0].decay_ms = 200;
    blit_channels[0].sustain = 0;
    blit_channels[0].release_ms = 50;
    blit_audio_channel_trigger_attack(&blit_channels[0]);
}

static void update(uint32_t time) {
    (void)time;

    // 1. Piano Keys (A, B, X, Y)
    if (blit_buttons.pressed & BLIT_BUTTON_A) trigger_note(440); // A4
    if (blit_buttons.pressed & BLIT_BUTTON_B) trigger_note(494); // B4
    if (blit_buttons.pressed & BLIT_BUTTON_X) trigger_note(523); // C5
    if (blit_buttons.pressed & BLIT_BUTTON_Y) trigger_note(587); // D5

    // 2. Waveform Selector (D-Pad Left/Right)
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_LEFT) {
        if (current_waveform > 0) current_waveform--;
        else current_waveform = 4;
    }
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_RIGHT) {
        if (current_waveform < 4) current_waveform++;
        else current_waveform = 0;
    }
}

static void render(uint32_t time) {
    (void)time;
    char buf[64];

    // Clear Screen
    blit_fb.pen = (blit_pen_t){20, 20, 40, 255};
    blit_surface_clear(&blit_fb);

    // Title
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "AUDIO LABORATORY", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    // Waveform Info
    blit_fb.pen = (blit_pen_t){100, 255, 100, 255};
    sprintf(buf, "WAVEFORM: %s", waveform_names[current_waveform]);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 40), true, BLIT_ALIGN_LEFT);
    blit_fb.pen = (blit_pen_t){100, 100, 100, 255};
    blit_surface_text(&blit_fb, "DPAD L/R to cycle", &blit_minimal_font, blit_point_init(10, 52), true, BLIT_ALIGN_LEFT);

    // Piano Visualization
    int piano_x = 10, piano_y = 100;
    const char *labels[] = {"A4", "B4", "C5", "D5"};
    uint32_t buttons[] = {BLIT_BUTTON_A, BLIT_BUTTON_B, BLIT_BUTTON_X, BLIT_BUTTON_Y};
    
    for (int i = 0; i < 4; i++) {
        bool pressed = (blit_buttons.state & buttons[i]) != 0;
        blit_fb.pen = pressed ? (blit_pen_t){255, 255, 0, 255} : (blit_pen_t){200, 200, 200, 255};
        blit_surface_fill_rect(&blit_fb, blit_rect_init(piano_x + (i * 50), piano_y, 45, 80));
        
        blit_fb.pen = (blit_pen_t){0, 0, 0, 255};
        blit_surface_text(&blit_fb, labels[i], &blit_minimal_font, blit_point_init(piano_x + (i * 50) + 15, piano_y + 60), true, BLIT_ALIGN_LEFT);
    }

    // Channel Monitor (8 channels)
    blit_fb.pen = (blit_pen_t){255, 255, 255, 128};
    blit_surface_text(&blit_fb, "CH MONITOR", &blit_minimal_font, blit_point_init(10, 200), true, BLIT_ALIGN_LEFT);
    
    for (int i = 0; i < 8; i++) {
        bool active = blit_channels[i].adsr_phase != BLIT_ADSR_OFF;
        blit_fb.pen = active ? (blit_pen_t){0, 255, 0, 255} : (blit_pen_t){50, 50, 50, 255};
        blit_surface_fill_rect(&blit_fb, blit_rect_init(10 + (i * 38), 215, 30, 10));
    }
}

const blit_app_t app_test_audio = {
    .name = "Audio Lab",
    .init = init,
    .update = update,
    .render = render
};
