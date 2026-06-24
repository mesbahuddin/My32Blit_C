/**
 * @file    test_tilemap.c
 * @brief   Tilemap demo with visual effects — parity with reference SDK tilemap-test
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/graphics/tilemap.h"
#include "engine/input.h"
#include "engine/types/mat3.h"
#include "engine/math/constants.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* State                                                                       */
/* -------------------------------------------------------------------------- */

static blit_tilemap_t map;
static blit_surface_t spritesheet;
static uint8_t *sprite_data;
static uint8_t *map_data;
static uint32_t current_time;
static int effect = 0;
static int effect_count = 9;
static uint32_t rng_state = 12345;

static const char *effect_names[] = {
    "zoom",
    "dream",
    "ripple",
    "rotozoom",
    "warp",
    "perspective",
    "water",
    "betamax",
    "shake"
};

/* -------------------------------------------------------------------------- */
/* Simple RNG (no stdlib rand on bare metal)                                  */
/* -------------------------------------------------------------------------- */

static uint32_t local_random(void) {
    rng_state = rng_state * 1103515245 + 12345;
    return (rng_state >> 16) & 0x7FFF;
}

/* -------------------------------------------------------------------------- */
/* Scanline effect callbacks                                                   */
/* -------------------------------------------------------------------------- */

#define MAP_CENTER_X 256.0f
#define MAP_CENTER_Y 256.0f
#define VIEW_CX      160.0f
#define VIEW_CY      120.0f

static blit_mat3_t fx_zoom(uint8_t y, void *user_data) {
    (void)y; (void)user_data;
    float progress = (sinf(current_time / 1000.0f) + 1.0f) * 0.5f;
    float scale = progress;

    blit_mat3_t t = blit_mat3_identity();
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(MAP_CENTER_X, MAP_CENTER_Y)));
    t = blit_mat3_mul_new(t, blit_mat3_scale(blit_vec2_init(scale, scale)));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(-VIEW_CX, -VIEW_CY)));
    return t;
}

static blit_mat3_t fx_dream(uint8_t y, void *user_data) {
    (void)user_data;
    float progress = (sinf(current_time / 2000.0f) + 1.0f) * 0.6f;
    if (progress > 1.0f) progress = 1.0f;

    float step = (current_time / 200.0f) + (y / 10.0f);
    float x_off = (sinf(step) * (cosf(step) * 50.0f)) * (1.0f - progress);

    blit_mat3_t t = blit_mat3_translation(
        blit_vec2_init(
            MAP_CENTER_X + x_off - VIEW_CX,
            MAP_CENTER_Y - VIEW_CY
        )
    );
    return t;
}

static blit_mat3_t fx_ripple(uint8_t y, void *user_data) {
    (void)user_data;
    float step = (current_time / 250.0f) + (y / 25.0f);
    float scale = (sinf(step) / 4.0f) + 1.0f;

    blit_mat3_t t = blit_mat3_identity();
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(MAP_CENTER_X, MAP_CENTER_Y)));
    t = blit_mat3_mul_new(t, blit_mat3_scale(blit_vec2_init(scale, scale)));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(-VIEW_CX, -VIEW_CY)));
    return t;
}

static blit_mat3_t fx_rotozoom(uint8_t y, void *user_data) {
    (void)y; (void)user_data;
    float progress = (sinf(current_time / 2000.0f) + 1.0f) * 0.5f;
    float angle = (1.0f - progress) * 360.0f;
    float scale = progress;

    blit_mat3_t t = blit_mat3_identity();
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(MAP_CENTER_X, MAP_CENTER_Y)));
    t = blit_mat3_mul_new(t, blit_mat3_rotation(angle * BLIT_PI / 180.0f));
    t = blit_mat3_mul_new(t, blit_mat3_scale(blit_vec2_init(scale, scale)));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(-VIEW_CX, -VIEW_CY)));
    return t;
}

static blit_mat3_t fx_warp(uint8_t y, void *user_data) {
    (void)user_data;
    float step = (current_time / 1000.0f) + (y / 100.0f);
    float x_off = sinf(step) * cosf(step) * 50.0f;
    float angle = sinf(current_time / 500.0f) * 50.0f;

    blit_mat3_t t = blit_mat3_identity();
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(140.0f, 140.0f)));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(x_off, 0.0f)));
    t = blit_mat3_mul_new(t, blit_mat3_rotation(angle * BLIT_PI / 180.0f));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(-VIEW_CX, -VIEW_CY)));
    return t;
}

static blit_mat3_t fx_perspective(uint8_t y, void *user_data) {
    (void)user_data;
    float progress = (sinf(current_time / 2000.0f) + 1.0f) * 0.5f;
    if (progress > 1.0f) progress = 1.0f;

    float scale = (y + 1) / 30.0f;

    blit_mat3_t t = blit_mat3_identity();
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(156.0f, 130.0f + progress * 80.0f)));
    t = blit_mat3_mul_new(t, blit_mat3_scale(blit_vec2_init(1.0f / scale, 1.0f / scale)));
    t = blit_mat3_mul_new(t, blit_mat3_translation(blit_vec2_init(-VIEW_CX, -VIEW_CY)));
    return t;
}

static blit_mat3_t fx_water(uint8_t y, void *user_data) {
    (void)user_data;
    float step = (current_time / 200.0f) + (y / 10.0f);
    float x_off = (sinf(step) + sinf(step / 3.0f) + sinf(step * 2.0f)) * 2.0f;

    return blit_mat3_translation(
        blit_vec2_init(
            156.0f + x_off - VIEW_CX,
            130.0f - VIEW_CY
        )
    );
}

static blit_mat3_t fx_betamax(uint8_t y, void *user_data) {
    (void)user_data;
    float step = (current_time / 250.0f) + (y / 25.0f);
    int scale = (int)((sinf(step) + 1.0f) * 5);
    float sx = 0, sy = 0;
    if (scale > 0) {
        sx = (float)((local_random() % scale) - scale / 2);
        sy = (float)((local_random() % scale) - scale / 2);
    }

    return blit_mat3_translation(
        blit_vec2_init(
            MAP_CENTER_X + sx - VIEW_CX,
            MAP_CENTER_Y + sy - VIEW_CY
        )
    );
}

static blit_mat3_t fx_shake(uint8_t y, void *user_data) {
    (void)user_data;
    (void)y;
    static uint32_t last_time = 0;
    static float sx = 0, sy = 0;

    if (current_time != last_time) {
        last_time = current_time;
        int clamp = 20;
        sx = (float)(local_random() % clamp);
        sy = (float)(local_random() % clamp);
        float s = sinf(current_time / 300.0f);
        if (s < 0.0f) s = 0.0f;
        sx *= s;
        sy *= s;
    }

    return blit_mat3_translation(
        blit_vec2_init(
            MAP_CENTER_X + sx - VIEW_CX,
            MAP_CENTER_Y + sy - VIEW_CY
        )
    );
}

static const blit_tilemap_scanline_cb effect_callbacks[] = {
    fx_zoom,
    fx_dream,
    fx_ripple,
    fx_rotozoom,
    fx_warp,
    fx_perspective,
    fx_water,
    fx_betamax,
    fx_shake
};

/* -------------------------------------------------------------------------- */
/* Procedural sprite generation — a simple platformer tileset                  */
/* -------------------------------------------------------------------------- */

static void generate_spritesheet(void) {
    /* 128x128 RGB565 = 16x16 tiles of 8x8 pixels */
    sprite_data = malloc(128 * 128 * 2);
    blit_surface_init(&spritesheet, sprite_data, BLIT_FORMAT_RGB565, blit_size_init(128, 128));

    /* Tile 0: dark grass (base) */
    /* Tile 1: light grass (variation) */
    /* Tile 2: dirt/earth */
    /* Tile 3: stone */
    /* Tile 4: water */
    /* Tile 5: brick/wall top */
    /* Tile 6: brick/wall body */
    /* Tile 7-15: decorations / patterns */

    uint16_t palette[] = {
        0x4208, /* dark green grass */
        0x7BE0, /* light green grass */
        0x8410, /* dirt brown */
        0x738E, /* grey stone */
        0x04FF, /* blue water */
        0xB596, /* red-brown brick */
        0x6B4D, /* dark brown */
        0xFD20, /* yellow deco */
        0x07FF, /* cyan deco */
        0xF81F, /* magenta deco */
    };

    for (int ty = 0; ty < 16; ty++) {
        for (int tx = 0; tx < 16; tx++) {
            int tile_id = ty * 16 + tx;
            uint16_t base_color;

            if (tile_id == 0) base_color = palette[0];
            else if (tile_id == 1) base_color = palette[1];
            else if (tile_id == 2) base_color = palette[2];
            else if (tile_id == 3) base_color = palette[3];
            else if (tile_id == 4) base_color = palette[4];
            else if (tile_id == 5) base_color = palette[5];
            else if (tile_id == 6) base_color = palette[6];
            else base_color = palette[tile_id % 10];

            for (int py = 0; py < 8; py++) {
                for (int px = 0; px < 8; px++) {
                    uint16_t c = base_color;

                    /* Add simple detail patterns per tile type */
                    if (tile_id == 0 && (px + py) % 3 == 0) {
                        c = palette[1]; /* grass blades */
                    } else if (tile_id == 3 && py == 0 && (px % 4) < 2) {
                        c = 0xFFFF; /* stone highlight */
                    } else if (tile_id == 4 && (px + py) % 4 == 0) {
                        c = 0xFFFF; /* water sparkle */
                    } else if (tile_id == 5) {
                        if (py == 0) c = 0xFFFF;
                        else if (px % 4 == 0) c = palette[6]; /* mortar lines */
                    } else if (tile_id == 6) {
                        if (px % 4 == 0 || py % 4 == 0) c = palette[6]; /* brick mortar */
                    }

                    sprite_data[(ty * 8 + py) * 128 + (tx * 8 + px)] = c;
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------- */
/* Procedural 64x64 tile map                                                  */
/* -------------------------------------------------------------------------- */

static void generate_map(void) {
    int w = 64, h = 64;
    map_data = malloc(w * h);

    /* Seed-based pseudo-random for deterministic map */
    uint32_t seed = 42;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int idx = y * w + x;

            /* Border walls */
            if (x == 0 || x == w - 1 || y == 0 || y == h - 1) {
                map_data[idx] = 5; /* brick top */
            }
            /* Inner structures — scattered walls and rooms */
            else if (y == 16 && (x > 4 && x < 20)) {
                map_data[idx] = 6; /* brick body */
            } else if (y == 32 && (x > 10 && x < 50)) {
                map_data[idx] = 6;
            } else if (y == 48 && (x > 20 && x < 60)) {
                map_data[idx] = 6;
            } else if (x == 20 && (y > 16 && y < 32)) {
                map_data[idx] = 6;
            } else if (x == 40 && (y > 32 && y < 48)) {
                map_data[idx] = 6;
            }
            /* Water patches */
            else if ((x >= 30 && x < 36 && y >= 40 && y < 46) ||
                     (x >= 8 && x < 14 && y >= 8 && y < 14)) {
                map_data[idx] = 4; /* water */
            }
            /* Stone paths */
            else if ((y == 16 || y == 32 || y == 48) &&
                     (((seed = seed * 1103515245 + 12345) >> 16) % 3 == 0)) {
                map_data[idx] = 3; /* stone on borders */
            }
            /* Grass variations */
            else if (((seed = seed * 1103515245 + 12345) >> 16) % 5 == 0) {
                map_data[idx] = 1; /* light grass */
            } else if (((seed = seed * 1103515245 + 12345) >> 16) % 10 == 0) {
                map_data[idx] = 2; /* dirt */
            }
            /* Default fill */
            else {
                map_data[idx] = 0; /* dark grass */
            }
        }
    }
}

/* -------------------------------------------------------------------------- */
/* App callbacks                                                               */
/* -------------------------------------------------------------------------- */

void test_tilemap_init(void) {
    generate_spritesheet();
    generate_map();

    /* 64x64 power-of-two map */
    blit_tilemap_init(&map, map_data, NULL, blit_size_init(64, 64), &spritesheet);
    map.repeat = BLIT_TILEMAP_REPEAT;
    map.default_tile_id = 0;
    map.empty_tile_id = -1;
}

void test_tilemap_update(uint32_t time) {
    current_time = time;

    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_DOWN)) {
        effect = (effect + 1) % effect_count;
    }
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_UP)) {
        effect = (effect - 1 + effect_count) % effect_count;
    }

    /* Also allow A/B to cycle */
    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        effect = (effect + 1) % effect_count;
    }
    if (blit_buttons_pressed(BLIT_BUTTON_B)) {
        effect = (effect - 1 + effect_count) % effect_count;
    }
}

void test_tilemap_render(uint32_t time) {
    (void)time;
    blit_surface_t *fb = &blit_fb;

    fb->pen = blit_pen_init(39, 39, 54, 255);
    blit_surface_clear(fb);

    /* Draw tilemap with current effect callback */
    blit_tilemap_draw(&map, fb, blit_rect_init(0, 0, 320, 240),
                      effect_callbacks[effect], NULL);

    /* Effect name list */
    fb->pen = blit_pen_init(0, 0, 0, 255);
    blit_surface_fill_rect(fb, blit_rect_init(0, 0, 320, 14));

    for (int i = 0; i < effect_count; i++) {
        if (i == effect)
            fb->pen = blit_pen_init(255, 255, 255, 255);
        else
            fb->pen = blit_pen_init(255, 255, 255, 100);

        blit_surface_text(fb, effect_names[i], &blit_minimal_font,
                          blit_point_init(5, 19 + i * 10), true, BLIT_ALIGN_LEFT);
    }

    /* Header bar */
    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_fill_rect(fb, blit_rect_init(0, 0, 320, 14));
    fb->pen = blit_pen_init(0, 0, 0, 255);
    blit_surface_text(fb, "Tilemap demo", &blit_minimal_font,
                      blit_point_init(5, 4), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_tilemap = {
    .name = "Tilemap Test",
    .init = test_tilemap_init,
    .update = test_tilemap_update,
    .render = test_tilemap_render
};
