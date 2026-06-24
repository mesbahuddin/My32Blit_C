/**
 * @file    timer.h
 * @brief   Software timers for the 32Blit engine.
 */

#ifndef BLIT_TIMER_H
#define BLIT_TIMER_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct blit_timer_t blit_timer_t;

typedef void (*blit_timer_callback_t)(blit_timer_t *timer);

typedef enum {
    BLIT_TIMER_UNINITIALISED = 0,
    BLIT_TIMER_STOPPED,
    BLIT_TIMER_RUNNING,
    BLIT_TIMER_PAUSED,
    BLIT_TIMER_FINISHED
} blit_timer_state_t;

struct blit_timer_t {
    blit_timer_callback_t callback;
    uint32_t duration;      // how many milliseconds between callbacks
    uint32_t started;       // system time when timer started
    uint32_t paused;        // time when timer was paused
    int32_t loops;          // number of times to repeat timer (-1 == forever)
    int32_t loop_count;
    blit_timer_state_t state;
    void *user_data;        // Optional user data
};

void blit_timer_init(blit_timer_t *t, blit_timer_callback_t callback, uint32_t duration, int32_t loops);
void blit_timer_start(blit_timer_t *t);
void blit_timer_pause(blit_timer_t *t);
void blit_timer_stop(blit_timer_t *t);

bool blit_timer_is_running(blit_timer_t *t);
bool blit_timer_is_paused(blit_timer_t *t);
bool blit_timer_is_stopped(blit_timer_t *t);
bool blit_timer_is_finished(blit_timer_t *t);

// Global updates
void blit_update_timers(uint32_t time);
void blit_timer_register(blit_timer_t *t);
void blit_timer_unregister(blit_timer_t *t);

#ifdef __cplusplus
}
#endif

#endif // BLIT_TIMER_H
