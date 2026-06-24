#include "engine/engine.h"
#include "engine/app.h"
#include "engine/graphics/decode/image.h"
#include "logger/logger.h"

static blit_surface_t test_img;
static bool loaded = false;

static void test_jpeg_init(void) {
    blit_set_screen_mode(BLIT_SCREEN_MODE_HIRES);
    // Ensure you have a file named 'test.jpg' on the root of your SD card
    loaded = blit_image_load_file(&test_img, "test.jpg");
}

static void test_jpeg_update(uint32_t time) {
    (void)time;
}

static void test_jpeg_render(uint32_t time) {
    (void)time;
    blit_fb.pen = (blit_pen_t){0, 0, 50, 255};
    blit_surface_clear(&blit_fb);

    if (loaded) {
        // Center the 240x240 image on the 320x240 screen
        int x = (320 - test_img.bounds.w) / 2;
        int y = (240 - test_img.bounds.h) / 2;
        blit_surface_blit(&blit_fb, &test_img, 
            (blit_rect_t){0, 0, test_img.bounds.w, test_img.bounds.h}, 
            (blit_point_t){x, y}, 0);
    } else {
        blit_fb.pen = (blit_pen_t){255, 0, 0, 255};
        blit_surface_text(&blit_fb, "Failed to load test.jpg", &blit_minimal_font, (blit_point_t){80, 60}, true, BLIT_ALIGN_CENTER_CENTER);
    }
}

const blit_app_t app_test_jpeg = {
    .name = "JPEG Test",
    .init = test_jpeg_init,
    .update = test_jpeg_update,
    .render = test_jpeg_render
};
