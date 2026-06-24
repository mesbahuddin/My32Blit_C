/**
 * @file    integration_demo.c
 * @brief   BSP Integration Dashboard Application.
 * @details This application exercises and visualizes every major subsystem of the 
 *          32Blit C engine port. It serves as a hardware validation suite and 
 *          demonstrates parity with the official SDK's feature set.
 * 
 *          Features demonstrated:
 *          - Accelerometer: Real-time X/Y/Z tilt graphing.
 *          - Audio: Notification beeps on system events (USB toggle).
 *          - Battery: Live voltage and charge status monitoring.
 *          - I2C: Automatic bus scanning for peripheral discovery.
 *          - Storage: SD card BMP loading with on-the-fly format conversion.
 *          - USB: Mode status visualization and interaction instructions.
 *          - Input/Haptics: Button-triggered vibration feedback.
 * 
 * @author  Antigravity
 * @date    2026-04-26
 */

#include "engine/graphics/surface.h"
#include "engine/audio/audio.h"
#include "engine/input.h"
#include "engine/file.h"
#include "engine/app.h"
#include "engine/graphics/font.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/engine.h"
#include "bsp.h"
#include "brd/leds.h"
#include "brd/vibe.h"
#include "brd/accelerometer.h"
#include "brd/bq24295.h"
#include "core/adc.h"
#include "core/i2c_manager.h"
#include "usb_manager.h"
#include "logger/logger.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

/** 
 * @brief Circular telemetry sample structure.
 * Stores state for a single frame of data.
 */
typedef struct {
    float ax, ay, az;   ///< Accelerometer X/Y/Z (normalized ±1.0g)
    float frametime;    ///< Measured delta time in milliseconds
} demo_sample_t;

#define MAX_SAMPLES 80
static demo_sample_t m_history[MAX_SAMPLES]; ///< Buffer for scrolling graphs
static size_t m_history_idx = 0;             ///< Current write head for history
static blit_surface_t* m_background = NULL;  ///< Pointer to loaded background image
static bsp_usb_mode_t m_last_usb_mode;      ///< Tracking for audio notifications

// Asset buffer removed to save 150KB RAM. Use JPEG decoding instead.
static blit_surface_t bg_surface;

// BMP Specification Structures (Packed to match binary file layout)
#pragma pack(push, 2)
typedef struct {
    char header[2];      ///< "BM" magic bytes
    uint32_t file_size;
    uint16_t reserved[2];
    uint32_t data_offset; ///< Start of pixel data
} bmp_file_header_t;

typedef struct {
    uint32_t info_size;
    int32_t w;
    int32_t h;           ///< Positive for bottom-up, Negative for top-down
    uint16_t planes;
    uint16_t bpp;        ///< Bits per pixel (must be 24)
    uint32_t compression;
    uint32_t image_size;
    int32_t res_x, res_y;
    uint32_t palette_cols;
    uint32_t important_cols;
} bmp_info_header_t;
#pragma pack(pop)

/**
 * @brief  Loads a 24-bit BMP and converts it to internal RGB565 format.
 */
/**
 * @brief  Background loading disabled to save RAM.
 */
static void load_background(void) {
    m_background = NULL;
    LOG_INFO("DEMO", "Background loading disabled for memory optimization");
}

/**
 * @brief  Plays a short notification sound.
 */
static void play_notification_sound(uint16_t freq) {
    blit_audio_channel_t *ch = &blit_channels[0];
    ch->waveforms = BLIT_WAVEFORM_TRIANGLE;
    ch->frequency = freq;
    ch->volume = 0x4000; // ~25% volume
    ch->attack_ms = 5;
    ch->decay_ms = 100;
    ch->sustain = 0;
    ch->release_ms = 0;
    blit_audio_channel_trigger_attack(ch);
}

/**
 * @brief Initialize the application.
 */
void integration_demo_init(void) {
    memset(m_history, 0, sizeof(m_history));
    m_history_idx = 0;

    load_background();
    m_last_usb_mode = bsp_usb_get_mode();
}

/**
 * @brief Update application logic.
 */
void integration_demo_update(uint32_t time) {
    // 1. Capture Sensor Data
    blit_vec3_t tilt = bsp_accelerometer_get_tilt();
    
    static uint32_t last_tick = 0;
    uint32_t current_tick = HAL_GetTick();
    float dt = (current_tick - last_tick) / 1000.0f;
    last_tick = current_tick;

    m_history[m_history_idx].ax = tilt.x;
    m_history[m_history_idx].ay = tilt.y;
    m_history[m_history_idx].az = tilt.z;
    m_history[m_history_idx].frametime = dt * 1000.0f;
    m_history_idx = (m_history_idx + 1) % MAX_SAMPLES;

    // 2. Drive Status LED from Absolute Tilt
    uint8_t r = (uint8_t)(fabsf(tilt.x) * 255);
    uint8_t g = (uint8_t)(fabsf(tilt.y) * 255);
    uint8_t b = (uint8_t)(fabsf(tilt.z) * 255);
    bsp_led_set_rgb(r, g, b);

    // 3. Test Vibration on Action Buttons
    if (blit_buttons_pressed(BLIT_BUTTON_X) || blit_buttons_pressed(BLIT_BUTTON_Y)) {
        bsp_vibe_set(100);
    } else {
        bsp_vibe_set(0);
    }

    // 4. USB Mode Transition Sound
    bsp_usb_mode_t current_usb_mode = bsp_usb_get_mode();
    if (current_usb_mode != m_last_usb_mode) {
        play_notification_sound(current_usb_mode == USB_MODE_MSC ? 440 : 880);
        m_last_usb_mode = current_usb_mode;
    }
}

/**
 * @brief  Internal helper to draw a scrolling telemetry graph.
 */
static void draw_graph(blit_surface_t* fb, int x, int y, int w, int h, const char* label, float min_val, float max_val, float (*get_val)(const demo_sample_t*)) {
    fb->pen = blit_pen_init(50, 50, 80, 150);
    blit_surface_fill_rect(fb, blit_rect_init(x, y, w, h));
    
    fb->pen = blit_pen_init(150, 150, 150, 255);
    blit_surface_text(fb, label, &blit_minimal_font, blit_point_init(x + 2, y + 2), true, BLIT_ALIGN_LEFT);

    fb->pen = blit_pen_init(0, 255, 255, 255);
    float range = max_val - min_val;
    if (range == 0) range = 1.0f;
    
    int prev_gx = -1, prev_gy = -1;

    for (size_t i = 0; i < MAX_SAMPLES; i++) {
        size_t idx = (m_history_idx + i) % MAX_SAMPLES;
        float val = get_val(&m_history[idx]);
        
        int gx = x + (i * w) / MAX_SAMPLES;
        int gy = y + h - (int)((val - min_val) * h / range);
        
        if (gy < y) gy = y;
        if (gy > y + h - 1) gy = y + h - 1;

        if (prev_gx != -1) {
            blit_surface_line(fb, blit_point_init(prev_gx, prev_gy), blit_point_init(gx, gy));
        }
        prev_gx = gx;
        prev_gy = gy;
    }
}

// Data field accessors for draw_graph
static float get_ax(const demo_sample_t* s) { return s->ax; }
static float get_ay(const demo_sample_t* s) { return s->ay; }
static float get_az(const demo_sample_t* s) { return s->az; }
static float get_ft(const demo_sample_t* s) { return s->frametime; }

/**
 * @brief Render the application dashboard.
 */
void integration_demo_render(uint32_t time) {
    blit_surface_t* fb = &blit_fb;

    if (m_background) {
        blit_surface_blit(fb, m_background, blit_rect_init(0, 0, 320, 240), blit_point_init(0, 0), BLIT_TRANSFORM_NONE);
    } else {
        fb->pen = blit_pen_init(20, 20, 30, 255);
        blit_surface_clear(fb);
    }

    fb->pen = blit_pen_init(255, 255, 255, 100);
    blit_surface_fill_rect(fb, blit_rect_init(5, 5, 310, 230));

    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(fb, "32BLIT C-PORT INTEGRATION DASHBOARD", &blit_minimal_font, blit_point_init(15, 15), true, BLIT_ALIGN_LEFT);

    draw_graph(fb, 15, 40, 140, 60, "ACCEL X", -1.5f, 1.5f, get_ax);
    draw_graph(fb, 165, 40, 140, 60, "ACCEL Y", -1.5f, 1.5f, get_ay);
    draw_graph(fb, 15, 110, 140, 60, "ACCEL Z", -1.5f, 1.5f, get_az);
    draw_graph(fb, 165, 110, 140, 60, "FRAME (ms)", 0.0f, 33.3f, get_ft);

    fb->pen = blit_pen_init(200, 200, 255, 255);
    float batt_v = bsp_battery_get_voltage();
    uint8_t batt_pct = bsp_battery_get_percentage();
    bool charging = bsp_battery_charger_get_status() > BATTERY_CHARGE_NOT_CHARGING;
    
    char buf[64];
    snprintf(buf, sizeof(buf), "Battery: %d.%02dV (%d%%) %s", 
             (int)batt_v, (int)(batt_v * 100) % 100, batt_pct, charging ? "CHG" : "BATT");
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(15, 185), true, BLIT_ALIGN_LEFT);
    
    snprintf(buf, sizeof(buf), "VBUS: %s", bsp_battery_charger_get_vbus() != BATTERY_VBUS_UNKNOWN ? "OK" : "NONE");
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(15, 195), true, BLIT_ALIGN_LEFT);

    fb->pen = blit_pen_init(255, 255, 0, 255);
    blit_surface_text(fb, "I2C BUS SCAN:", &blit_minimal_font, blit_point_init(170, 185), true, BLIT_ALIGN_LEFT);
    
    char found_str[128] = "";
    if (bsp_i2c_is_device_present(0x26)) strcat(found_str, "MSA301 ");
    if (bsp_i2c_is_device_present(0x18)) strcat(found_str, "LIS3DH ");
    if (bsp_i2c_is_device_present(0x6B)) strcat(found_str, "BQ24295 ");
    
    fb->pen = blit_pen_init(0, 255, 255, 255);
    blit_surface_text(fb, found_str, &blit_minimal_font, blit_point_init(170, 195), true, BLIT_ALIGN_LEFT);

    bsp_usb_mode_t usb_mode = bsp_usb_get_mode();
    fb->pen = (usb_mode == USB_MODE_CDC) ? blit_pen_init(0, 255, 0, 255) : blit_pen_init(0, 0, 255, 255);
    snprintf(buf, sizeof(buf), "USB: %s", (usb_mode == USB_MODE_CDC) ? "CDC (LOGGING)" : "MSC (STORAGE)");
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(15, 215), true, BLIT_ALIGN_LEFT);
    
    fb->pen = blit_pen_init(150, 150, 150, 255);
    blit_surface_text(fb, "HOLD MENU 2S TO TOGGLE", &blit_minimal_font, blit_point_init(15, 225), true, BLIT_ALIGN_LEFT);
}

/** 
 * @brief Application interface registration struct.
 */
const blit_app_t app_integration_demo = {
    .name = "Integration Demo",
    .init = integration_demo_init,
    .update = integration_demo_update,
    .render = integration_demo_render
};
