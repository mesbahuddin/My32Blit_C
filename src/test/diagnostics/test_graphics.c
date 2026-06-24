#include "engine/app.h"
#include "engine/input.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/app_manager.h"
#include <stdio.h>
#include <stdlib.h>

#define TAG "GRAPHICS_TEST"

static int mode = 0; // 0: Primitives, 1: Blending, 2: Performance
static uint32_t primitive_count = 100;

static void init(void) {
    mode = 0;
}

static void update(uint32_t time) {
    (void)time;
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_LEFT) {
        if (mode > 0) mode--;
        else mode = 2;
    }
    if (blit_buttons.pressed & BLIT_BUTTON_DPAD_RIGHT) {
        if (mode < 2) mode++;
        else mode = 0;
    }

    if (blit_buttons.state & BLIT_BUTTON_DPAD_UP) primitive_count += 5;
    if (blit_buttons.state & BLIT_BUTTON_DPAD_DOWN) {
        if (primitive_count > 5) primitive_count -= 5;
    }
}

static void render(uint32_t time) {
    (void)time;
    char buf[64];

    // Background (Dark Red to verify it's running)
    blit_fb.pen = (blit_pen_t){50, 0, 0, 255};
    blit_surface_clear(&blit_fb);

    if (mode == 0) {
        // Mode 0: Random Primitives
        srand(1234); // Deterministic for visual check
        for (uint32_t i = 0; i < primitive_count; i++) {
            blit_fb.pen = (blit_pen_t){rand() % 255, rand() % 255, rand() % 255, 255};
            int x = rand() % 320;
            int y = rand() % 240;
            int w = rand() % 50 + 5;
            int h = rand() % 50 + 5;
            
            if (i % 2 == 0)
                blit_surface_fill_rect(&blit_fb, blit_rect_init(x, y, w, h));
            else
                blit_surface_line(&blit_fb, blit_point_init(x, y), blit_point_init(x + w, y + h));
        }
        
        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        sprintf(buf, "PRIMITIVES: %lu", (unsigned long)primitive_count);
        blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
    } 
    else if (mode == 1) {
        // Mode 1: Alpha Blending
        for (int i = 0; i < 5; i++) {
            blit_fb.pen = (blit_pen_t){255, 0, 0, 100}; // Red Semi-trans
            blit_surface_fill_rect(&blit_fb, blit_rect_init(50 + i * 20, 50, 60, 60));
            
            blit_fb.pen = (blit_pen_t){0, 255, 0, 100}; // Green Semi-trans
            blit_surface_fill_rect(&blit_fb, blit_rect_init(80 + i * 20, 80, 60, 60));

            blit_fb.pen = (blit_pen_t){0, 0, 255, 100}; // Blue Semi-trans
            blit_surface_fill_rect(&blit_fb, blit_rect_init(110 + i * 20, 110, 60, 60));
        }
        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        blit_surface_text(&blit_fb, "ALPHA BLENDING TEST", &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
    }
    else if (mode == 2) {
        // Mode 2: Full Screen Stress
        uint32_t start = time; // This is actually 'now' passed from update/render
        (void)start;
        
        for (int y = 0; y < 240; y += 10) {
            for (int x = 0; x < 320; x += 10) {
                blit_fb.pen = (blit_pen_t){(x + time / 10) % 255, (y + time / 10) % 255, 150, 255};
                blit_surface_fill_rect(&blit_fb, blit_rect_init(x, y, 9, 9));
            }
        }
        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        sprintf(buf, "FPS: %lu", (unsigned long)blit_app_manager_get_fps());
        blit_surface_text(&blit_fb, buf, &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
    }

    // Common Footer
    blit_fb.pen = (blit_pen_t){255, 255, 255, 200};
    blit_surface_text(&blit_fb, "DPAD L/R: Mode | U/D: Count", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_graphics = {
    .name = "Graphics Bench",
    .init = init,
    .update = update,
    .render = render
};
