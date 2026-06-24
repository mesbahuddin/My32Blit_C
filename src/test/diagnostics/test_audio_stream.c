/**
 * @file    test_audio_stream.c
 * @brief   Testing suite for Phase 17: Audio Streaming (WAV & MP3).
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/input.h"
#include "engine/audio/audio.h"
#include "engine/audio/wav_stream.h"
#include "engine/audio/mp3_stream.h"
#include "brd/sd_card.h"
#include <stdio.h>

static blit_wav_stream_t wav_stream;
static blit_mp3_stream_t mp3_stream;

static bool has_wav = false;
static bool has_mp3 = false;
static float master_volume = 1.5f;
static int wav_underruns = 0;
static int mp3_underruns = 0;

/**
 * @brief Initializes the audio stream test application.
 *        Prepares the hardware audio system and attempts to load test files from the SD card.
 */
void test_audio_stream_init(void) {
    blit_audio_init();
    blit_audio_set_volume(master_volume);

    // 1. Initialize the memory structures for the streams
    blit_wav_stream_init(&wav_stream);
    blit_mp3_stream_init(&mp3_stream);

    // 2. Initialize the SD card filesystem so we can read from it!
    bsp_sd_card_init();

    // 3. Try to load test files from SD card root directory
    // You must provide test.wav and test.mp3 in the SD root for this test to play audio.
    has_wav = blit_wav_stream_load(&wav_stream, "test.wav");
    has_mp3 = blit_mp3_stream_load(&mp3_stream, "test.mp3", false); // Skip duration calc to save boot time
}

/**
 * @brief Updates the audio test application state every frame.
 *        Handles user input for playing/pausing streams and crucially, updates the buffers.
 * @param time Current system time in milliseconds.
 */
void test_audio_stream_update(uint32_t time) {
    // A Button: Play/Pause WAV file
    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        if (has_wav) {
            if (blit_wav_stream_is_playing(&wav_stream)) {
                blit_wav_stream_pause(&wav_stream);
            } else {
                blit_wav_stream_play(&wav_stream, 0, BLIT_WAV_PLAY_LOOP); // Play on channel 0, looping
            }
        }
    }

    // B Button: Play/Pause MP3 file
    if (blit_buttons_pressed(BLIT_BUTTON_B)) {
        if (has_mp3) {
            if (blit_mp3_stream_is_playing(&mp3_stream)) {
                blit_mp3_stream_pause(&mp3_stream);
            } else {
                blit_mp3_stream_play(&mp3_stream, 1, BLIT_MP3_PLAY_LOOP); // Play on channel 1, looping
            }
        }
    }

    // Volume control
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_UP)) {
        master_volume += 0.1f;
        if (master_volume > 2.0f) master_volume = 2.0f;
        blit_audio_set_volume(master_volume);
    }
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_DOWN)) {
        master_volume -= 0.1f;
        if (master_volume < 0.0f) master_volume = 0.0f;
        blit_audio_set_volume(master_volume);
    }

    // CRITICAL: Must update streams regularly in the main thread to refill buffers and decode chunks!
    // If these are not called, the audio callback will underrun and emit silence.
    if (has_wav) {
        if (blit_wav_stream_is_playing(&wav_stream) && !wav_stream.current_sample) wav_underruns++;
        blit_wav_stream_update(&wav_stream);
    }
    if (has_mp3) {
        if (blit_mp3_stream_is_playing(&mp3_stream) && !mp3_stream.current_sample) mp3_underruns++;
        blit_mp3_stream_update(&mp3_stream);
    }
}

void test_audio_stream_render(uint32_t time) {
    blit_surface_t* fb = &blit_fb;

    fb->pen = blit_pen_init(20, 20, 40, 255);
    blit_surface_clear(fb);

    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(fb, "Phase 17: Audio Streaming", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    char buf[128];
    
    snprintf(buf, sizeof(buf), "Volume: %.1f (DPAD U/D)", master_volume);
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 30), true, BLIT_ALIGN_LEFT);

    // WAV Status
    if (has_wav) {
        snprintf(buf, sizeof(buf), "[A] WAV (test.wav): %s (Underruns: %d)", blit_wav_stream_is_playing(&wav_stream) ? "PLAYING" : "PAUSED", wav_underruns);
        fb->pen = blit_wav_stream_is_playing(&wav_stream) ? blit_pen_init(0, 255, 0, 255) : blit_pen_init(255, 255, 0, 255);
        blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 50), true, BLIT_ALIGN_LEFT);
    } else {
        snprintf(buf, sizeof(buf), "[A] WAV (test.wav): NOT FOUND OR INVALID");
        fb->pen = blit_pen_init(255, 0, 0, 255);
        blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 50), true, BLIT_ALIGN_LEFT);
        fb->pen = blit_pen_init(200, 100, 100, 255);
        blit_surface_text(fb, "WAV must be Mono, 11kHz or 22kHz, PCM!", &blit_minimal_font, blit_point_init(10, 62), true, BLIT_ALIGN_LEFT);
    }

    // MP3 Status
    if (has_mp3) {
        snprintf(buf, sizeof(buf), "[B] MP3 (test.mp3): %s", blit_mp3_stream_is_playing(&mp3_stream) ? "PLAYING" : "PAUSED");
        fb->pen = blit_mp3_stream_is_playing(&mp3_stream) ? blit_pen_init(0, 255, 0, 255) : blit_pen_init(255, 255, 0, 255);
    } else {
        snprintf(buf, sizeof(buf), "[B] MP3 (test.mp3): NOT FOUND");
        fb->pen = blit_pen_init(255, 0, 0, 255);
    }
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 80), true, BLIT_ALIGN_LEFT);

    fb->pen = blit_pen_init(150, 150, 150, 255);
    blit_surface_text(fb, "Put test.wav and test.mp3 on SD card", &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_audio_stream = {
    .name = "Audio Stream Test",
    .init = test_audio_stream_init,
    .update = test_audio_stream_update,
    .render = test_audio_stream_render
};
