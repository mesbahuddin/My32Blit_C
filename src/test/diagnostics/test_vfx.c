/**
 * @file    test_vfx.c
 * @brief   Testing suite for Phase 16: Engine Utilities (Timers, Tweens, Particles)
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/primitive.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/input.h"
#include "engine/timer.h"
#include "engine/tween.h"
#include "engine/particle.h"
#include <stdio.h>
#include <stdlib.h>

static blit_timer_t flash_timer;
static bool bg_flash = false;

static blit_tween_t bounce_tween;
static blit_particle_generator_t pg;

// Easing functions
static blit_tween_function_t easings[] = {
    blit_tween_linear,
    blit_tween_sine,
    blit_tween_ease_in_quad,
    blit_tween_ease_out_quad,
    blit_tween_ease_in_out_quad
};
static const char* easing_names[] = {
    "Linear",
    "Sine",
    "Ease-In Quad",
    "Ease-Out Quad",
    "Ease-InOut Quad"
};
static int current_easing = 4; // Start with ease_in_out_quad


/**
 * @brief Callback function to initialize a newly spawned particle.
 *        This sets the particle to start at the center of the screen with a random outward velocity.
 * @param p Pointer to the newly spawned particle.
 */
static void my_particle_generator(blit_particle_t *p) {
    p->pos = blit_vec2_init(160, 120); // Center of screen
    
    // Random velocity outward
    float angle = ((float)rand() / RAND_MAX) * 3.14159f * 2.0f;
    float speed = 20.0f + ((float)rand() / RAND_MAX) * 50.0f;
    
    p->vel = blit_vec2_init(cosf(angle) * speed, sinf(angle) * speed);
}

/**
 * @brief Callback function triggered automatically by the software timer.
 * @param t Pointer to the timer that triggered this callback.
 */
static void my_timer_callback(blit_timer_t *t) {
    bg_flash = !bg_flash; // Toggle background color state
}

/**
 * @brief Initializes the VFX testing application.
 *        Sets up a repeating timer, a ping-pong tween, and a particle generator.
 */
void test_vfx_init(void) {
    // 1. Init Timer (flashes background every 500ms infinitely)
    blit_timer_init(&flash_timer, my_timer_callback, 500, -1);
    blit_timer_start(&flash_timer);

    // 2. Init Tween (bounces a box left and right over 2000ms)
    blit_tween_init(&bounce_tween, easings[current_easing], 50.0f, 270.0f, 2000, 1);
    blit_tween_start(&bounce_tween);

    // 3. Init Particle Generator (max 100 particles, 1000ms lifetime)
    blit_particle_generator_init(&pg, 100, 1000, my_particle_generator);
    pg.force = blit_vec2_init(0, 98.1f); // Gravity
}

/**
 * @brief Updates the VFX application state every frame.
 * @param time Current system time in milliseconds.
 */
void test_vfx_update(uint32_t time) {
    static uint32_t last_time = 0;
    uint32_t dt = time - last_time;
    last_time = time;

    // Update global systems
    blit_update_timers(time);
    blit_update_tweens(time);
    
    // Generate particles when holding A
    if (blit_buttons_state(BLIT_BUTTON_A)) {
        pg.generate_per_ms = 1000 * 50; // 50 particles per second
    } else {
        pg.generate_per_ms = 0;
    }

    blit_particle_generator_update(&pg, dt);

    // Ping-pong the tween manually by swapping its start and end values
    if (blit_tween_is_finished(&bounce_tween)) {
        float temp = bounce_tween.from;
        bounce_tween.from = bounce_tween.to;
        bounce_tween.to = temp;
        bounce_tween.function = easings[current_easing];
        blit_tween_start(&bounce_tween);
    }

    // Cycle Easing Functions
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_RIGHT)) {
        current_easing = (current_easing + 1) % 5;
    }
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_LEFT)) {
        current_easing = (current_easing + 4) % 5;
    }
}

/**
 * @brief Renders the VFX objects to the screen.
 * @param time Current system time in milliseconds.
 */
void test_vfx_render(uint32_t time) {
    blit_surface_t* fb = &blit_fb;

    // Clear background
    if (bg_flash) {
        fb->pen = blit_pen_init(50, 20, 20, 255);
    } else {
        fb->pen = blit_pen_init(20, 20, 30, 255);
    }
    blit_surface_clear(fb);

    // Render Tween Object
    fb->pen = blit_pen_init(255, 255, 0, 255);
    blit_surface_fill_rect(fb, blit_rect_init((int)bounce_tween.value - 10, 50, 20, 20));

    // Render Particles
    for(uint32_t i = 0; i < pg.max_particles; i++) {
        if (pg.particles[i].active) {
            // Fade color based on age
            uint8_t alpha = 255 - (uint8_t)(pg.particles[i].age * 255.0f);
            fb->pen = blit_pen_init(255, 100, 50, alpha);
            blit_surface_pixel(fb, blit_point_init((int)pg.particles[i].pos.x, (int)pg.particles[i].pos.y));
            // Draw a slightly larger pixel for visibility
            blit_surface_pixel(fb, blit_point_init((int)pg.particles[i].pos.x + 1, (int)pg.particles[i].pos.y));
            blit_surface_pixel(fb, blit_point_init((int)pg.particles[i].pos.x, (int)pg.particles[i].pos.y + 1));
            blit_surface_pixel(fb, blit_point_init((int)pg.particles[i].pos.x + 1, (int)pg.particles[i].pos.y + 1));
        }
    }

    // Draw UI
    fb->pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(fb, "Phase 16: Timers, Tweens, Particles", &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);
    blit_surface_text(fb, "Hold [A] for Particles", &blit_minimal_font, blit_point_init(10, 210), true, BLIT_ALIGN_LEFT);
    char buf[64];
    snprintf(buf, sizeof(buf), "Easing [Left/Right]: %s", easing_names[current_easing]);
    blit_surface_text(fb, buf, &blit_minimal_font, blit_point_init(10, 220), true, BLIT_ALIGN_LEFT);
}

const blit_app_t app_test_vfx = {
    .name = "VFX Test",
    .init = test_vfx_init,
    .update = test_vfx_update,
    .render = test_vfx_render
};
