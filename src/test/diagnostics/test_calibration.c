#include "engine/engine.h"
#include "engine/app.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/text.h"
#include "engine/graphics/primitive.h"
#include "core/adc.h"
#include "engine/input.h"
#include "engine/save.h"
#include "logger/logger.h"
#include <stdio.h>

#define TAG "CALIBRATION"

// Calibration save structure
typedef struct {
    uint32_t magic;
    uint16_t min_x;
    uint16_t max_x;
    uint16_t min_y;
    uint16_t max_y;
    uint16_t center_x;
    uint16_t center_y;
    float filter_alpha;
} joystick_calib_t;

// Tracked raw boundaries
static uint16_t raw_min_x = 65535;
static uint16_t raw_max_x = 0;
static uint16_t raw_min_y = 65535;
static uint16_t raw_max_y = 0;

// Tracked center (defaulting to middle range)
static uint16_t raw_center_x = 32768;
static uint16_t raw_center_y = 32768;

// Low-pass filter (Exponential Moving Average) states
static float smoothed_x = 32768.0f;
static float smoothed_y = 32768.0f;
static float filter_alpha = 0.15f; // Adjustable smoothing factor (lower = smoother)

// UI notification state
static uint32_t save_msg_timer = 0;

static void save_calibration(void) {
    joystick_calib_t calib = {
        .magic = 0xCA1B0001,
        .min_x = raw_min_x,
        .max_x = raw_max_x,
        .min_y = raw_min_y,
        .max_y = raw_max_y,
        .center_x = raw_center_x,
        .center_y = raw_center_y,
        .filter_alpha = filter_alpha
    };
    if (blit_save_data(&calib, sizeof(calib), -1)) {
        save_msg_timer = 60; // Show "Saved to SD!" for 60 frames (~1.2s)
        LOG_INFO(TAG, "Saved calibration data to SD card.");
    }
}

static void calibration_init(void) {
    LOG_INFO(TAG, "Joystick Calibration App Started");
    raw_min_x = 65535;
    raw_max_x = 0;
    raw_min_y = 65535;
    raw_max_y = 0;
    raw_center_x = 32768;
    raw_center_y = 32768;
    filter_alpha = 0.15f;
    save_msg_timer = 0;

    // Seed initial raw values
    uint16_t rx = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t ry = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);
    smoothed_x = (float)rx;
    smoothed_y = (float)ry;

    // Load from SD Card
    joystick_calib_t calib;
    if (blit_load_data(&calib, sizeof(calib), -1) && calib.magic == 0xCA1B0001) {
        raw_min_x = calib.min_x;
        raw_max_x = calib.max_x;
        raw_min_y = calib.min_y;
        raw_max_y = calib.max_y;
        raw_center_x = calib.center_x;
        raw_center_y = calib.center_y;
        filter_alpha = calib.filter_alpha;
        LOG_INFO(TAG, "Loaded calibration: MinX=%d MaxX=%d CenX=%d Alpha=%.2f",
                 raw_min_x, raw_max_x, raw_center_x, filter_alpha);
    } else {
        LOG_INFO(TAG, "No valid calibration save found. Using defaults.");
    }
}

static void calibration_update(uint32_t time) {
    (void)time;

    uint16_t rx = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t ry = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);

    // Filter raw readings to remove wobbling/noise
    smoothed_x = ((float)rx * filter_alpha) + (smoothed_x * (1.0f - filter_alpha));
    smoothed_y = ((float)ry * filter_alpha) + (smoothed_y * (1.0f - filter_alpha));

    // Expand bounds if valid readings (using raw values to find absolute physical limit)
    bool bounds_updated = false;
    if (rx < raw_min_x) { raw_min_x = rx; bounds_updated = true; }
    if (rx > raw_max_x) { raw_max_x = rx; bounds_updated = true; }
    if (ry < raw_min_y) { raw_min_y = ry; bounds_updated = true; }
    if (ry > raw_max_y) { raw_max_y = ry; bounds_updated = true; }

    if (bounds_updated) {
        // Auto-save boundary expansions
        save_calibration();
    }

    // Button A: Capture Center
    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        raw_center_x = rx;
        raw_center_y = ry;
        save_calibration();
    }

    // Button B: Reset Calibration
    if (blit_buttons_pressed(BLIT_BUTTON_B)) {
        raw_min_x = rx;
        raw_max_x = rx;
        raw_min_y = ry;
        raw_max_y = ry;
        raw_center_x = rx;
        raw_center_y = ry;
        smoothed_x = (float)rx;
        smoothed_y = (float)ry;
        save_calibration();
    }

    // DPAD Left: Increase Filtering (Reduce Alpha)
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_LEFT)) {
        filter_alpha -= 0.05f;
        if (filter_alpha < 0.01f) filter_alpha = 0.01f;
        save_calibration();
    }

    // DPAD Right: Decrease Filtering (Increase Alpha)
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_RIGHT)) {
        filter_alpha += 0.05f;
        if (filter_alpha > 1.0f) filter_alpha = 1.0f;
        save_calibration();
    }

    // Decrement save message UI timer
    if (save_msg_timer > 0) {
        save_msg_timer--;
    }
}

static void calibration_render(uint32_t time) {
    (void)time;

    // Dark slate background
    blit_fb.pen = (blit_pen_t){15, 18, 22, 255};
    blit_surface_clear(&blit_fb);

    // Title
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "JOYSTICK CALIBRATION & FILTERING", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    uint16_t rx = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t ry = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);

    // ==========================================
    // PANEL 1: RAW INPUT & BOUNDARIES (LEFT)
    // ==========================================
    int raw_box_cx = 60;
    int raw_box_cy = 100;
    int raw_box_w = 80;
    int raw_box_h = 80;

    // Label
    blit_fb.pen = (blit_pen_t){180, 180, 180, 255};
    blit_surface_text(&blit_fb, "RAW (WOBBLY)", &blit_minimal_font, blit_point_init(raw_box_cx, raw_box_cy - raw_box_h/2 - 12), true, BLIT_ALIGN_CENTER_H);

    // Box
    blit_fb.pen = (blit_pen_t){35, 38, 45, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(raw_box_cx - raw_box_w/2, raw_box_cy - raw_box_h/2, raw_box_w, raw_box_h));
    blit_fb.pen = (blit_pen_t){60, 65, 75, 255};
    blit_surface_line(&blit_fb, blit_point_init(raw_box_cx - raw_box_w/2, raw_box_cy), blit_point_init(raw_box_cx + raw_box_w/2, raw_box_cy));
    blit_surface_line(&blit_fb, blit_point_init(raw_box_cx, raw_box_cy - raw_box_h/2), blit_point_init(raw_box_cx, raw_box_cy + raw_box_h/2));

    // Map raw coordinate (0 - 65535) into the box
    int raw_cur_x = (raw_box_cx - raw_box_w/2) + (int)((float)rx / 65535.0f * (float)raw_box_w);
    int raw_cur_y = (raw_box_cy - raw_box_h/2) + (int)((float)ry / 65535.0f * (float)raw_box_h);

    // Draw min-max bounding box in green
    if (raw_max_x > raw_min_x && raw_max_y > raw_min_y) {
        int min_px = (raw_box_cx - raw_box_w/2) + (int)((float)raw_min_x / 65535.0f * (float)raw_box_w);
        int max_px = (raw_box_cx - raw_box_w/2) + (int)((float)raw_max_x / 65535.0f * (float)raw_box_w);
        int min_py = (raw_box_cy - raw_box_h/2) + (int)((float)raw_min_y / 65535.0f * (float)raw_box_h);
        int max_py = (raw_box_cy - raw_box_h/2) + (int)((float)raw_max_y / 65535.0f * (float)raw_box_h);

        blit_fb.pen = (blit_pen_t){0, 180, 80, 255};
        blit_surface_line(&blit_fb, blit_point_init(min_px, min_py), blit_point_init(max_px, min_py));
        blit_surface_line(&blit_fb, blit_point_init(min_px, max_py), blit_point_init(max_px, max_py));
        blit_surface_line(&blit_fb, blit_point_init(min_px, min_py), blit_point_init(min_px, max_py));
        blit_surface_line(&blit_fb, blit_point_init(max_px, min_py), blit_point_init(max_px, max_py));
    }

    // Draw raw center crosshair in blue
    int cen_px = (raw_box_cx - raw_box_w/2) + (int)((float)raw_center_x / 65535.0f * (float)raw_box_w);
    int cen_py = (raw_box_cy - raw_box_h/2) + (int)((float)raw_center_y / 65535.0f * (float)raw_box_h);
    blit_fb.pen = (blit_pen_t){50, 130, 240, 255};
    blit_surface_line(&blit_fb, blit_point_init(cen_px - 3, cen_py), blit_point_init(cen_px + 3, cen_py));
    blit_surface_line(&blit_fb, blit_point_init(cen_px, cen_py - 3), blit_point_init(cen_px, cen_py + 3));

    // Draw raw wobbly cursor (red)
    blit_fb.pen = (blit_pen_t){255, 60, 60, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(raw_cur_x - 2, raw_cur_y - 2, 5, 5));

    // ==========================================
    // PANEL 2: CALIBRATED & FILTERED (RIGHT)
    // ==========================================
    int cal_box_cx = 175;
    int cal_box_cy = 100;
    int cal_box_w = 80;
    int cal_box_h = 80;

    // Label
    blit_fb.pen = (blit_pen_t){180, 180, 180, 255};
    blit_surface_text(&blit_fb, "CALIBRATED (SMOOTH)", &blit_minimal_font, blit_point_init(cal_box_cx, cal_box_cy - cal_box_h/2 - 12), true, BLIT_ALIGN_CENTER_H);

    // Box
    blit_fb.pen = (blit_pen_t){35, 38, 45, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(cal_box_cx - cal_box_w/2, cal_box_cy - cal_box_h/2, cal_box_w, cal_box_h));
    blit_fb.pen = (blit_pen_t){60, 65, 75, 255};
    blit_surface_line(&blit_fb, blit_point_init(cal_box_cx - cal_box_w/2, cal_box_cy), blit_point_init(cal_box_cx + cal_box_w/2, cal_box_cy));
    blit_surface_line(&blit_fb, blit_point_init(cal_box_cx, cal_box_cy - cal_box_h/2), blit_point_init(cal_box_cx, cal_box_cy + cal_box_h/2));

    // Compute normalized output [-1.0f, 1.0f] using smoothed values and active calibration bounds
    float norm_x = 0.0f;
    float norm_y = 0.0f;

    if (smoothed_x < raw_center_x) {
        if (raw_center_x > raw_min_x) {
            norm_x = (smoothed_x - (float)raw_center_x) / (float)(raw_center_x - raw_min_x);
        }
    } else {
        if (raw_max_x > raw_center_x) {
            norm_x = (smoothed_x - (float)raw_center_x) / (float)(raw_max_x - raw_center_x);
        }
    }

    if (smoothed_y < raw_center_y) {
        if (raw_center_y > raw_min_y) {
            norm_y = (smoothed_y - (float)raw_center_y) / (float)(raw_center_y - raw_min_y);
        }
    } else {
        if (raw_max_y > raw_center_y) {
            norm_y = (smoothed_y - (float)raw_center_y) / (float)(raw_max_y - raw_center_y);
        }
    }

    // Clamp normalized outputs
    if (norm_x < -1.0f) norm_x = -1.0f;
    if (norm_x > 1.0f) norm_x = 1.0f;
    if (norm_y < -1.0f) norm_y = -1.0f;
    if (norm_y > 1.0f) norm_y = 1.0f;

    // Map normalized [-1.0, 1.0] onto the calibrated box coordinate space
    int cal_cur_x = cal_box_cx + (int)(norm_x * ((float)cal_box_w / 2.0f));
    int cal_cur_y = cal_box_cy + (int)(norm_y * ((float)cal_box_h / 2.0f));

    // Draw target center crosshair at exact center of the box (0,0 normalized)
    blit_fb.pen = (blit_pen_t){50, 150, 255, 255};
    blit_surface_line(&blit_fb, blit_point_init(cal_box_cx - 4, cal_box_cy), blit_point_init(cal_box_cx + 4, cal_box_cy));
    blit_surface_line(&blit_fb, blit_point_init(cal_box_cx, cal_box_cy - 4), blit_point_init(cal_box_cx, cal_box_cy + 4));

    // Draw calibrated smooth cursor (bright green)
    blit_fb.pen = (blit_pen_t){0, 255, 100, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(cal_cur_x - 3, cal_cur_y - 3, 6, 6));

    // ==========================================
    // STATS & PARAMETERS (RIGHT COL & BOTTOM)
    // ==========================================
    char buf[64];
    int txt_x = 225;
    int txt_y = 35;
    int txt_spacing = 11;

    blit_fb.pen = (blit_pen_t){200, 200, 200, 255};

    sprintf(buf, "Raw X: %u", rx);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing;

    sprintf(buf, "Raw Y: %u", ry);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing + 4;

    blit_fb.pen = (blit_pen_t){100, 220, 150, 255}; // Greenish for bounds
    sprintf(buf, "MinX: %u", raw_min_x);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing;

    sprintf(buf, "MaxX: %u", raw_max_x);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing;

    sprintf(buf, "MinY: %u", raw_min_y);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing;

    sprintf(buf, "MaxY: %u", raw_max_y);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing + 4;

    blit_fb.pen = (blit_pen_t){100, 180, 255, 255}; // Blue for center
    sprintf(buf, "CenX: %u", raw_center_x);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing;

    sprintf(buf, "CenY: %u", raw_center_y);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);
    txt_y += txt_spacing + 5;

    // Filter Strength indicator
    blit_fb.pen = (blit_pen_t){255, 200, 50, 255}; // Orange
    // Map alpha to a visual 0-100 filter strength percentage (lower alpha = higher filtering)
    int filter_pct = (int)((1.0f - filter_alpha) * 100.0f);
    sprintf(buf, "Filter: %d%%", filter_pct);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(txt_x, txt_y), true, BLIT_ALIGN_LEFT);

    // Normalized outputs at bottom
    blit_fb.pen = (blit_pen_t){0, 255, 100, 255};
    int btm_y = 155;
    sprintf(buf, "Calibrated Norm Output X: %.3f", norm_x);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, btm_y), true, BLIT_ALIGN_LEFT);
    btm_y += 11;
    sprintf(buf, "Calibrated Norm Output Y: %.3f", norm_y);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, btm_y), true, BLIT_ALIGN_LEFT);

    // Save success notification
    if (save_msg_timer > 0) {
        blit_fb.pen = (blit_pen_t){0, 255, 255, 255}; // Cyan
        blit_surface_text(&blit_fb, "SAVED TO SD!", &blit_minimal_font, blit_point_init(225, 155), true, BLIT_ALIGN_LEFT);
    }

    // Controls Help
    blit_fb.pen = (blit_pen_t){140, 140, 140, 255};
    int help_y = 180;
    blit_surface_text(&blit_fb, "CONTROLS:", &blit_minimal_font, blit_point_init(10, help_y), true, BLIT_ALIGN_LEFT);
    help_y += 10;
    blit_surface_text(&blit_fb, "A button: Capture center position", &blit_minimal_font, blit_point_init(10, help_y), true, BLIT_ALIGN_LEFT);
    help_y += 10;
    blit_surface_text(&blit_fb, "B button: Reset calibration range", &blit_minimal_font, blit_point_init(10, help_y), true, BLIT_ALIGN_LEFT);
    help_y += 10;
    blit_surface_text(&blit_fb, "DPAD L/R: Adjust noise filtering strength", &blit_minimal_font, blit_point_init(10, help_y), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_calibration = {
    .id = "calib",
    .name = "Joystick Calibrator",
    .init = calibration_init,
    .update = calibration_update,
    .render = calibration_render
};
