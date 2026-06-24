/**
 * @file    test_mode7.c
 * @brief   Testing suite for Phase 15: Perspective & Math (Mode 7)
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/graphics/tilemap.h"
#include "engine/graphics/mode7.h"
#include "engine/input.h"
#include <stdio.h>
#include <stdlib.h>

static blit_tilemap_t map;
static blit_surface_t spritesheet;
static uint8_t *map_data;
static uint16_t *sprite_data;

// Camera state
static blit_vec2_t camera_pos;
static float camera_angle = 0.0f;
static float camera_fov = 1.0f;     // Approx 60 degrees
static float camera_near = 10.0f;
static float camera_far = 300.0f;
static float camera_height = 80.0f; // Horizon line Y position

/**
 * @brief Initializes the Mode 7 perspective testing application.
 *        This creates a procedural texture and maps it into a 3D floor plane.
 */
void test_mode7_init(void) {
    // 1. Create a dummy spritesheet (128x128 RGB565)
    // 16x16 tiles of 8x8 pixels each
    sprite_data = malloc(128 * 128 * 2);
    blit_surface_init(&spritesheet, (uint8_t*)sprite_data, BLIT_FORMAT_RGB565, blit_size_init(128, 128));

    // Fill spritesheet with a checkerboard of colors
    for(int y = 0; y < 16; y++) {
        for(int x = 0; x < 16; x++) {
            uint16_t color = ((x * 15) << 11) | ((y * 4) << 5) | 0x1F;
            if ((x+y)%2 == 0) color = ~color;
            
            // Draw 8x8 block into spritesheet
            for(int py = 0; py < 8; py++) {
                for(int px = 0; px < 8; px++) {
                    sprite_data[(y*8 + py) * 128 + (x*8 + px)] = color;
                }
            }
        }
    }

    // 2. Create a dummy map (64x64 tiles)
    map_data = malloc(64 * 64);
    for(int i = 0; i < 64 * 64; i++) {
        int x = i % 64;
        int y = i / 64;
        map_data[i] = (x ^ y) % 16;
    }

    // 3. Initialize Tilemap
    blit_tilemap_init(&map, map_data, NULL, blit_size_init(64, 64), &spritesheet);
    map.repeat = BLIT_TILEMAP_REPEAT;
    map.empty_tile_id = -1;

    camera_pos = blit_vec2_init(0, 0);
}

/**
 * @brief Updates the Mode 7 camera state every frame based on user input.
 * @param time Current system time in milliseconds.
 */
void test_mode7_update(uint32_t time) {
    // Rotate Camera (Yaw)
    if (blit_buttons_state(BLIT_BUTTON_DPAD_LEFT))  camera_angle -= 0.05f;
    if (blit_buttons_state(BLIT_BUTTON_DPAD_RIGHT)) camera_angle += 0.05f;

    // Move Camera Forward/Back
    blit_vec2_t forward = blit_vec2_init(0, -1);
    blit_mat3_t rot = blit_mat3_rotation(camera_angle);
    blit_vec2_transform(&forward, &rot);

    if (blit_buttons_state(BLIT_BUTTON_DPAD_UP)) {
        camera_pos.x += forward.x * 2.0f;
        camera_pos.y += forward.y * 2.0f;
    }
    if (blit_buttons_state(BLIT_BUTTON_DPAD_DOWN)) {
        camera_pos.x -= forward.x * 2.0f;
        camera_pos.y -= forward.y * 2.0f;
    }

    // Pitch (Horizon Height)
    if (blit_buttons_state(BLIT_BUTTON_X)) camera_height += 1.0f;
    if (blit_buttons_state(BLIT_BUTTON_B)) camera_height -= 1.0f;

    // FOV adjustments
    if (blit_buttons_state(BLIT_BUTTON_Y)) camera_fov -= 0.02f;
    if (blit_buttons_state(BLIT_BUTTON_A)) camera_fov += 0.02f;
}

/**
 * @brief Renders the 3D perspective floor and UI overlay.
 * @param time Current system time in milliseconds.
 */
void test_mode7_render(uint32_t time) {
    blit_surface_t* fb = &blit_fb;

    // Clear background (Sky)
    fb->pen = blit_pen_init(135, 206, 235, 255); // Sky blue
    blit_surface_clear(fb);

    // Draw Mode 7 Floor
    blit_rect_t viewport = blit_rect_init(0, (int)camera_height, fb->bounds.w, fb->bounds.h - (int)camera_height);
    blit_mode7_draw(fb, &map, camera_fov, camera_angle, camera_pos, camera_near, camera_far, viewport);

    // Draw UI
    fb->pen = blit_pen_init(0, 0, 0, 150);
    blit_surface_fill_rect(fb, blit_rect_init(5, 5, 160, 45));

    fb->pen = blit_pen_init(255, 255, 255, 255);
    char buf[64];
    snprintf(buf, sizeof(buf), "POS: %.1f, %.1f", camera_pos.x, camera_pos.y);
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "ANG: %.2f FOV: %.2f", camera_angle, camera_fov);
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 20), true, BLIT_ALIGN_LEFT);
    snprintf(buf, sizeof(buf), "HORIZON: %.0f", camera_height);
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 30), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_mode7 = {
    .name = "Mode7 Test",
    .init = test_mode7_init,
    .update = test_mode7_update,
    .render = test_mode7_render
};
