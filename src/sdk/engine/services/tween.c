/**
 * @file    tween.c
 * @brief   Software tweens for the 32Blit engine.
 */
#include "tween.h"
#include "engine/engine.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_TWEENS 32

static blit_tween_t *active_tweens[MAX_TWEENS] = {0};
static uint32_t active_tweens_count = 0;

/**
 * @brief  Initializes a software tween for smooth value interpolation.
 * @param  t         Pointer to the tween structure.
 * @param  function  Easing function to use (e.g., blit_tween_ease_in_quad).
 * @param  start     The starting float value.
 * @param  end       The target float value.
 * @param  duration  Time in milliseconds the tween should take to complete.
 * @param  loops     Number of times to repeat the tween (-1 for infinite).
 */
void blit_tween_init(blit_tween_t *t, blit_tween_function_t function, float start, float end, uint32_t duration, int32_t loops) {
    t->function = function;
    t->from = start;
    t->to = end;
    t->value = start;
    t->duration = duration;
    t->loops = loops;
    t->loop_count = 0;
    t->started = 0;
    t->paused = 0;
    t->state = BLIT_TWEEN_STOPPED;
}

/**
 * @brief  Starts or resumes a tween. Automatically registers it with the global tween list.
 * @param  t  Pointer to the tween.
 */
void blit_tween_start(blit_tween_t *t) {
    if (t->state == BLIT_TWEEN_UNINITIALISED) return;
    
    if (t->state == BLIT_TWEEN_PAUSED) {
        t->started += (blit_now() - t->paused);
        t->paused = 0;
    } else {
        t->started = blit_now();
        t->loop_count = 0;
        t->value = t->from;
    }
    
    t->state = BLIT_TWEEN_RUNNING;
    blit_tween_register(t);
}

/**
 * @brief  Pauses a running tween.
 * @param  t  Pointer to the tween.
 */
void blit_tween_pause(blit_tween_t *t) {
    if (t->state == BLIT_TWEEN_RUNNING) {
        t->paused = blit_now();
        t->state = BLIT_TWEEN_PAUSED;
    }
}

void blit_tween_stop(blit_tween_t *t) {
    t->state = BLIT_TWEEN_STOPPED;
}

bool blit_tween_is_running(blit_tween_t *t) { return t->state == BLIT_TWEEN_RUNNING; }
bool blit_tween_is_paused(blit_tween_t *t) { return t->state == BLIT_TWEEN_PAUSED; }
bool blit_tween_is_stopped(blit_tween_t *t) { return t->state == BLIT_TWEEN_STOPPED; }
bool blit_tween_is_finished(blit_tween_t *t) { return t->state == BLIT_TWEEN_FINISHED; }

void blit_tween_register(blit_tween_t *t) {
    for (uint32_t i = 0; i < active_tweens_count; i++) {
        if (active_tweens[i] == t) return;
    }
    if (active_tweens_count < MAX_TWEENS) {
        active_tweens[active_tweens_count++] = t;
    }
}

void blit_tween_unregister(blit_tween_t *t) {
    for (uint32_t i = 0; i < active_tweens_count; i++) {
        if (active_tweens[i] == t) {
            for (uint32_t j = i; j < active_tweens_count - 1; j++) {
                active_tweens[j] = active_tweens[j+1];
            }
            active_tweens_count--;
            return;
        }
    }
}

/**
 * @brief  Updates all globally registered active tweens.
 *         Must be called exactly once per frame in the main update loop.
 * @param  time  The current absolute system time in milliseconds.
 */
void blit_update_tweens(uint32_t time) {
    for (uint32_t i = 0; i < active_tweens_count; i++) {
        blit_tween_t *tween = active_tweens[i];

        if (tween->state == BLIT_TWEEN_RUNNING) {
            uint32_t time_running = time - tween->started;
            uint32_t expected_loop_count = time_running / tween->duration;

            if (expected_loop_count > (uint32_t)tween->loop_count) {
                tween->loop_count = expected_loop_count;
                if (tween->loops > 0 && tween->loop_count >= tween->loops) {
                    tween->state = BLIT_TWEEN_FINISHED;
                    tween->value = tween->to; // clamp to end
                    continue;
                }
            }

            uint32_t local_time = time_running % tween->duration;
            float c = tween->to - tween->from;
            tween->value = tween->function(local_time, tween->from, c, tween->duration);
        }
    }
}

// Easing Functions
float blit_tween_linear(uint32_t t, float b, float c, uint32_t d) {
    return c * t / d + b;
}

float blit_tween_sine(uint32_t t, float b, float c, uint32_t d) {
    return -c / 2.0f * (cosf(M_PI * t / d) - 1.0f) + b;
}

float blit_tween_ease_in_quad(uint32_t t, float b, float c, uint32_t d) {
    float tc = (float)t / d;
    return c * tc * tc + b;
}

float blit_tween_ease_out_quad(uint32_t t, float b, float c, uint32_t d) {
    float tc = (float)t / d;
    return -c * tc * (tc - 2.0f) + b;
}

float blit_tween_ease_in_out_quad(uint32_t t, float b, float c, uint32_t d) {
    float tc = (float)t / (d / 2.0f);
    if (tc < 1.0f) return c / 2.0f * tc * tc + b;
    tc--;
    return -c / 2.0f * (tc * (tc - 2.0f) - 1.0f) + b;
}
