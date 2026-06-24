#include "engine/engine.h"
#include "engine/app.h"
#include "engine/graphics/text.h"
#include <stdio.h>

static uint32_t val1, val2, val3;

static void test_rng_init(void) {
    blit_set_screen_mode(BLIT_SCREEN_MODE_LORES);
    val1 = blit_random();
    val2 = blit_random();
    val3 = blit_random();
}

static void test_rng_update(uint32_t time) {
    (void)time;
}

static void test_rng_render(uint32_t time) {
    (void)time;
    blit_fb.pen = (blit_pen_t){0, 0, 0, 255};
    blit_surface_clear(&blit_fb);

    char buf[64];
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, "RNG Test (HW)", &blit_minimal_font, (blit_point_t){10, 10}, false, BLIT_ALIGN_LEFT);

    sprintf(buf, "R1: %08lX", val1);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, (blit_point_t){10, 30}, false, BLIT_ALIGN_LEFT);
    sprintf(buf, "R2: %08lX", val2);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, (blit_point_t){10, 45}, false, BLIT_ALIGN_LEFT);
    sprintf(buf, "R3: %08lX", val3);
    blit_surface_text(&blit_fb, buf, &blit_minimal_font, (blit_point_t){10, 60}, false, BLIT_ALIGN_LEFT);
    
    blit_surface_text(&blit_fb, "Reboot to check persistence", &blit_minimal_font, (blit_point_t){10, 100}, false, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_rng = {
    .name = "RNG Test",
    .init = test_rng_init,
    .update = test_rng_update,
    .render = test_rng_render
};
