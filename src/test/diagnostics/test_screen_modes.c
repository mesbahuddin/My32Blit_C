/**
 * @file    test_screen_modes.c
 * @brief   Tests all three screen modes: hires, lores, and hires_palette
 * @details Press A to cycle: HIRES (320x240) → LORES (160x120) → PALETTE (320x240 CLUT)
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/input.h"
#include "logger/logger.h"
#include <math.h>
#include <string.h>

#define TAG "SCRMODE"

/* -------------------------------------------------------------------------- */
/* State                                                                       */
/* -------------------------------------------------------------------------- */

static int screen_mode = 0; /* 0=hires, 1=lores, 2=palette */
static const int NUM_MODES = 3;

static float bx = 10.0f, by = 10.0f, bvx = 1.5f, bvy = 1.2f;
static uint8_t test_palette[256 * 4]; /* ARGB8888 */
static bool palette_generated = false;

/* -------------------------------------------------------------------------- */
/* Palette generation                                                          */
/* -------------------------------------------------------------------------- */

static void generate_palette(int shift) {
    for (int i = 0; i < 256; i++) {
        float t = ((i + shift) & 0xFF) / 255.0f;
        float r, g, b;

        /* Rainbow cycle: red → yellow → green → cyan → blue → magenta → red */
        float hue = t * 6.0f;
        int sector = (int)hue;
        float frac = hue - sector;

        switch (sector & 3) {
            case 0: r = 1.0f; g = frac;   b = 0.0f; break;
            case 1: r = 1.0f - frac; g = 1.0f; b = 0.0f; break;
            case 2: r = 0.0f; g = 1.0f; b = frac;   break;
            case 3: r = 0.0f; g = 1.0f - frac; b = 1.0f; break;
        }

        test_palette[i * 4 + 0] = (uint8_t)(r * 255);
        test_palette[i * 4 + 1] = (uint8_t)(g * 255);
        test_palette[i * 4 + 2] = (uint8_t)(b * 255);
        test_palette[i * 4 + 3] = 255;
    }
}

/* -------------------------------------------------------------------------- */
/* Hires rendering (320x240 RGB565)                                           */
/* -------------------------------------------------------------------------- */

static void render_hires(blit_surface_t *fb, uint32_t time) {
    /* Gradient background */
    for (int y = 0; y < 240; y += 4) {
        fb->pen = blit_pen_init(
            (uint8_t)(y * 255 / 240),
            (uint8_t)(128 + sinf(time / 1000.0f + y / 40.0f) * 60),
            (uint8_t)(255 - y * 255 / 240),
            255
        );
        blit_surface_fill_rect(fb, blit_rect_init(0, y, 320, 4));
    }

    /* Bouncing rectangle */
    int w = fb->bounds.w;
    int h = fb->bounds.h;
    fb->pen = blit_pen_init(255, 220, 50, 255);
    blit_surface_fill_rect(fb, blit_rect_init((int)bx, (int)by, 40, 30));

    /* Rotating color circle */
    fb->pen = blit_pen_init(
        (uint8_t)(128 + sinf(time / 500.0f) * 127),
        (uint8_t)(128 + sinf(time / 700.0f) * 127),
        (uint8_t)(128 + sinf(time / 300.0f) * 127),
        255
    );
    int cx = w / 2, cy = h / 2;
    blit_surface_circle(fb, blit_point_init(cx, cy), 50);

    /* Crosshair lines */
    fb->pen = blit_pen_init(255, 255, 255, 200);
    blit_surface_line(fb, blit_point_init(cx - 60, cy), blit_point_init(cx + 60, cy));
    blit_surface_line(fb, blit_point_init(cx, cy - 60), blit_point_init(cx, cy + 60));

    /* Grid */
    fb->pen = blit_pen_init(255, 255, 255, 40);
    for (int gx = 0; gx < w; gx += 32) {
        blit_surface_line(fb, blit_point_init(gx, 0), blit_point_init(gx, h));
    }
    for (int gy = 0; gy < h; gy += 32) {
        blit_surface_line(fb, blit_point_init(0, gy), blit_point_init(w, gy));
    }

    /* Title bar */
    fb->pen = blit_pen_init(0, 0, 0, 200);
    blit_surface_fill_rect(fb, blit_rect_init(0, 0, w, 16));
    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(fb, "HIRES 320x240 RGB565", &blit_minimal_font,
                      blit_point_init(4, 4), true, BLIT_ALIGN_LEFT);
}

/* -------------------------------------------------------------------------- */
/* Lores rendering (160x120 RGB565, hardware upscaled to 320x240)             */
/* -------------------------------------------------------------------------- */

static void render_lores(blit_surface_t *fb, uint32_t time) {
    int w = fb->bounds.w; /* 160 */
    int h = fb->bounds.h; /* 120 */

    /* Dark background */
    fb->pen = blit_pen_init(20, 20, 40, 255);
    blit_surface_clear(fb);

    /* Animated color bands (drawn at lores resolution — big chunky pixels) */
    for (int y = 0; y < h; y += 8) {
        fb->pen = blit_pen_init(
            (uint8_t)((y * 3 + (int)(time / 50)) & 0xFF),
            (uint8_t)((y * 2 + 80) & 0xFF),
            (uint8_t)((y + 160) & 0xFF),
            255
        );
        blit_surface_fill_rect(fb, blit_rect_init(0, y, w, 8));
    }

    /* Large bouncing circle (lores = chunky) */
    int cx = (int)(w / 2 + sinf(time / 800.0f) * 40);
    int cy = (int)(h / 2 + cosf(time / 600.0f) * 25);
    fb->pen = blit_pen_init(255, 100, 50, 255);
    blit_surface_circle(fb, blit_point_init(cx, cy), 15);

    /* Another circle */
    int cx2 = (int)(w / 2 - sinf(time / 500.0f) * 35);
    int cy2 = (int)(h / 3 + cosf(time / 400.0f) * 20);
    fb->pen = blit_pen_init(50, 255, 100, 255);
    blit_surface_circle(fb, blit_point_init(cx2, cy2), 10);

    /* Grid at lores resolution — 1 grid cell = 2x2 pixels on screen */
    fb->pen = blit_pen_init(255, 255, 255, 60);
    for (int gx = 0; gx < w; gx += 16) {
        blit_surface_line(fb, blit_point_init(gx, 0), blit_point_init(gx, h));
    }
    for (int gy = 0; gy < h; gy += 16) {
        blit_surface_line(fb, blit_point_init(0, gy), blit_point_init(w, gy));
    }

    /* Title bar */
    fb->pen = blit_pen_init(0, 0, 0, 220);
    blit_surface_fill_rect(fb, blit_rect_init(0, 0, w, 10));
    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(fb, "LORES 160x120", &blit_minimal_font,
                      blit_point_init(2, 2), true, BLIT_ALIGN_LEFT);
}

/* -------------------------------------------------------------------------- */
/* Palette rendering (320x240 indexed color via CLUT)                          */
/* -------------------------------------------------------------------------- */

static void render_palette(blit_surface_t *fb, uint32_t time) {
    int w = fb->bounds.w; /* 320 */
    int h = fb->bounds.h; /* 240 */

    /* Animate palette — only regenerate when shift changes */
    int pal_shift = (int)(time / 40) & 0xFF;
    static int last_pal_shift = -1;
    if (pal_shift != last_pal_shift) {
        last_pal_shift = pal_shift;
        generate_palette(pal_shift);
        blit_set_screen_palette(test_palette, 256);
        blit_fb.palette = (blit_pen_t *)test_palette;
    }

    /* Gradient background — same layout as hires but using palette indices */
    for (int y = 0; y < h; y += 4) {
        uint8_t idx = (uint8_t)((y * 255 / h + pal_shift) & 0xFF);
        fb->pen = blit_pen_init(0, 0, 0, idx);
        blit_surface_fill_rect(fb, blit_rect_init(0, y, w, 4));
    }

    /* Bouncing rectangle — same physics, drawn with palette index */
    fb->pen = blit_pen_init(0, 0, 0, (uint8_t)((128 + pal_shift) & 0xFF));
    blit_surface_fill_rect(fb, blit_rect_init((int)bx, (int)by, 40, 30));

    /* Rotating color circle — same center, uses animated index */
    uint8_t circ_idx = (uint8_t)((time / 10) & 0xFF);
    fb->pen = blit_pen_init(0, 0, 0, circ_idx);
    int cx = w / 2, cy = h / 2;
    blit_surface_circle(fb, blit_point_init(cx, cy), 50);

    /* Crosshair lines — matches hires */
    fb->pen = blit_pen_init(0, 0, 0, 0);
    blit_surface_line(fb, blit_point_init(cx - 60, cy), blit_point_init(cx + 60, cy));
    blit_surface_line(fb, blit_point_init(cx, cy - 60), blit_point_init(cx, cy + 60));

    /* Grid — matches hires */
    for (int gx = 0; gx < w; gx += 32) {
        fb->pen = blit_pen_init(0, 0, 0, 0);
        blit_surface_line(fb, blit_point_init(gx, 0), blit_point_init(gx, h));
    }
    for (int gy = 0; gy < h; gy += 32) {
        fb->pen = blit_pen_init(0, 0, 0, 0);
        blit_surface_line(fb, blit_point_init(0, gy), blit_point_init(w, gy));
    }

    /* Title bar — same position as hires */
    fb->pen = blit_pen_init(0, 0, 0, 0);
    blit_surface_fill_rect(fb, blit_rect_init(0, 0, w, 16));
    fb->pen = blit_pen_init(0, 0, 0, 0xFF);
    blit_surface_fill_rect(fb, blit_rect_init(4, 4, 160, 8));
}

/* -------------------------------------------------------------------------- */
/* App callbacks                                                               */
/* -------------------------------------------------------------------------- */

void test_screen_modes_init(void) {
    generate_palette(0);
    palette_generated = true;
    LOG_INFO(TAG, "Screen Modes Test initialized");
    LOG_INFO(TAG, "Press A to cycle: HIRES -> LORES -> PALETTE");
}

static const char *mode_names[] = {"HIRES", "LORES", "PALETTE"};

void test_screen_modes_update(uint32_t time) {
    (void)time;

    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        screen_mode = (screen_mode + 1) % NUM_MODES;
        LOG_INFO(TAG, "Switching to mode %d: %s", screen_mode, mode_names[screen_mode]);

        switch (screen_mode) {
            case 0: blit_set_screen_mode(BLIT_SCREEN_MODE_HIRES);          break;
            case 1: blit_set_screen_mode(BLIT_SCREEN_MODE_LORES);          break;
            case 2: blit_set_screen_mode(BLIT_SCREEN_MODE_HIRES_PALETTE); break;
        }

        LOG_INFO(TAG, "After switch: fb %dx%d fmt=%d pbf=%p",
                 blit_fb.bounds.w, blit_fb.bounds.h, blit_fb.format, (void *)blit_fb.pbf);
    }
}

void test_screen_modes_render(uint32_t time) {
    blit_surface_t *fb = &blit_fb;

    /* Update bouncing rect physics */
    bx += bvx;
    by += bvy;
    if (bx <= 0 || bx >= fb->bounds.w - 40) bvx = -bvx;
    if (by <= 0 || by >= fb->bounds.h - 30) bvy = -bvy;

    switch (screen_mode) {
        case 0: render_hires(fb, time);   break;
        case 1: render_lores(fb, time);   break;
        case 2: render_palette(fb, time); break;
    }

    /* Mode indicator (bottom of screen) */
    /* In lores mode this will be at small coords and upscaled */
    const char *mode_labels[] = {"[A] HIRES", "[A] LORES", "[A] PALETTE"};
    if (screen_mode != 2) {
        /* RGB modes — text works normally */
        fb->pen = blit_pen_init(0, 0, 0, 180);
        blit_surface_fill_rect(fb, blit_rect_init(0, fb->bounds.h - 14, fb->bounds.w, 14));
        fb->pen = blit_pen_init(255, 255, 255, 255);
        blit_surface_text(fb, mode_labels[screen_mode], &blit_minimal_font,
                          blit_point_init(4, fb->bounds.h - 12), true, BLIT_ALIGN_LEFT);
    } else {
        /* Palette mode — draw indicator using palette indices */
        fb->pen = blit_pen_init(0, 0, 0, 0);
        blit_surface_fill_rect(fb, blit_rect_init(0, fb->bounds.h - 14, fb->bounds.w, 14));
        fb->pen = blit_pen_init(0, 0, 0, 0xFF);
        blit_surface_fill_rect(fb, blit_rect_init(2, fb->bounds.h - 12, 80, 8));
    }
}

const blit_app_t app_test_screen_modes = {
    .name = "Screen Modes Test",
    .init = test_screen_modes_init,
    .update = test_screen_modes_update,
    .render = test_screen_modes_render
};
