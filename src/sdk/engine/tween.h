/**
 * @file    tween.h
 * @brief   Software tweens for the 32Blit engine.
 */

#ifndef BLIT_TWEEN_H
#define BLIT_TWEEN_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct blit_tween_t blit_tween_t;

typedef float (*blit_tween_function_t)(uint32_t t, float b, float c, uint32_t d);

typedef enum {
    BLIT_TWEEN_UNINITIALISED = 0,
    BLIT_TWEEN_STOPPED,
    BLIT_TWEEN_RUNNING,
    BLIT_TWEEN_PAUSED,
    BLIT_TWEEN_FINISHED
} blit_tween_state_t;

struct blit_tween_t {
    blit_tween_function_t function;
    float from;
    float to;
    float value;

    uint32_t duration;
    int32_t loops;
    int32_t loop_count;
    uint32_t started;
    uint32_t paused;
    blit_tween_state_t state;
};

void blit_tween_init(blit_tween_t *t, blit_tween_function_t function, float start, float end, uint32_t duration, int32_t loops);
void blit_tween_start(blit_tween_t *t);
void blit_tween_pause(blit_tween_t *t);
void blit_tween_stop(blit_tween_t *t);

bool blit_tween_is_running(blit_tween_t *t);
bool blit_tween_is_paused(blit_tween_t *t);
bool blit_tween_is_stopped(blit_tween_t *t);
bool blit_tween_is_finished(blit_tween_t *t);

// Easing Functions
float blit_tween_sine(uint32_t t, float b, float c, uint32_t d);
float blit_tween_linear(uint32_t t, float b, float c, uint32_t d);
float blit_tween_ease_in_quad(uint32_t t, float b, float c, uint32_t d);
float blit_tween_ease_out_quad(uint32_t t, float b, float c, uint32_t d);
float blit_tween_ease_in_out_quad(uint32_t t, float b, float c, uint32_t d);

// Global updates
void blit_update_tweens(uint32_t time);
void blit_tween_register(blit_tween_t *t);
void blit_tween_unregister(blit_tween_t *t);

#ifdef __cplusplus
}
#endif

#endif // BLIT_TWEEN_H
