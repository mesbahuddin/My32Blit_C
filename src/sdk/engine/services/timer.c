/**
 * @file    timer.c
 * @brief   Software timers for the 32Blit engine.
 */
#include "timer.h"
#include "engine/engine.h"
#include <string.h>

#define MAX_TIMERS 32

static blit_timer_t *active_timers[MAX_TIMERS] = {0};
static uint32_t active_timers_count = 0;

/**
 * @brief  Initializes a software timer.
 * @param  t         Pointer to the timer structure.
 * @param  callback  Function pointer to be called when the timer triggers.
 * @param  duration  Time in milliseconds between callbacks.
 * @param  loops     Number of times to loop. Set to -1 for an infinite looping timer.
 */
void blit_timer_init(blit_timer_t *t, blit_timer_callback_t callback, uint32_t duration, int32_t loops) {
    t->callback = callback;
    t->duration = duration;
    t->loops = loops;
    t->loop_count = 0;
    t->started = 0;
    t->paused = 0;
    t->state = BLIT_TIMER_STOPPED;
    t->user_data = NULL;
}

/**
 * @brief  Starts or resumes a timer. Automatically registers it with the global timer list.
 * @param  t  Pointer to the timer structure.
 */
void blit_timer_start(blit_timer_t *t) {
    if (t->state == BLIT_TIMER_UNINITIALISED) return;
    
    if (t->state == BLIT_TIMER_PAUSED) {
        t->started += (blit_now() - t->paused);
        t->paused = 0;
    } else {
        t->started = blit_now();
        t->loop_count = 0;
    }
    
    t->state = BLIT_TIMER_RUNNING;
    blit_timer_register(t);
}

/**
 * @brief  Pauses a running timer. Can be resumed later with blit_timer_start().
 * @param  t  Pointer to the timer structure.
 */
void blit_timer_pause(blit_timer_t *t) {
    if (t->state == BLIT_TIMER_RUNNING) {
        t->paused = blit_now();
        t->state = BLIT_TIMER_PAUSED;
    }
}

/**
 * @brief  Stops a timer entirely, resetting its progress.
 * @param  t  Pointer to the timer structure.
 */
void blit_timer_stop(blit_timer_t *t) {
    t->state = BLIT_TIMER_STOPPED;
}

bool blit_timer_is_running(blit_timer_t *t) { return t->state == BLIT_TIMER_RUNNING; }
bool blit_timer_is_paused(blit_timer_t *t) { return t->state == BLIT_TIMER_PAUSED; }
bool blit_timer_is_stopped(blit_timer_t *t) { return t->state == BLIT_TIMER_STOPPED; }
bool blit_timer_is_finished(blit_timer_t *t) { return t->state == BLIT_TIMER_FINISHED; }

/**
 * @brief  Registers a timer with the global update loop.
 * @note   Usually called automatically by blit_timer_start().
 * @param  t  Pointer to the timer.
 */
void blit_timer_register(blit_timer_t *t) {
    // Check if already registered
    for (uint32_t i = 0; i < active_timers_count; i++) {
        if (active_timers[i] == t) return;
    }
    if (active_timers_count < MAX_TIMERS) {
        active_timers[active_timers_count++] = t;
    }
}

/**
 * @brief  Removes a timer from the global update loop.
 * @param  t  Pointer to the timer.
 */
void blit_timer_unregister(blit_timer_t *t) {
    for (uint32_t i = 0; i < active_timers_count; i++) {
        if (active_timers[i] == t) {
            // Shift down
            for (uint32_t j = i; j < active_timers_count - 1; j++) {
                active_timers[j] = active_timers[j+1];
            }
            active_timers_count--;
            return;
        }
    }
}

/**
 * @brief  Updates all globally registered active timers.
 *         Must be called exactly once per frame in the main update loop.
 * @param  time  The current absolute system time in milliseconds.
 */
void blit_update_timers(uint32_t time) {
    for (uint32_t i = 0; i < active_timers_count; i++) {
        blit_timer_t *timer = active_timers[i];

        if (timer->state == BLIT_TIMER_RUNNING) {
            uint32_t time_running = time - timer->started;
            uint32_t expected_loop_count = time_running / timer->duration;

            if (expected_loop_count > (uint32_t)timer->loop_count) {
                timer->loop_count = expected_loop_count;
                if (timer->callback) {
                    timer->callback(timer);
                }

                if (timer->loops > 0 && timer->loop_count >= timer->loops) {
                    timer->state = BLIT_TIMER_FINISHED;
                }
            }
        }
    }
}
