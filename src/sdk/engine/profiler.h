/**
 * @file    profiler.h
 * @brief   Performance profiling utilities for the 32Blit engine.
 */

#ifndef BLIT_PROFILER_H
#define BLIT_PROFILER_H

#include <stdint.h>
#include <stdbool.h>
#include "graphics/surface.h"

/**
 * @brief Structure containing timing metrics for the profiler.
 */
typedef struct {
    uint32_t logic_cycles;      ///< Cycles spent in update/logic
    uint32_t render_cycles;     ///< Cycles spent in render/flip
    uint32_t total_cycles;      ///< Total cycles since last frame
    
    float logic_ms;             ///< Calculated logic time in milliseconds
    float render_ms;            ///< Calculated render time in milliseconds
    float total_ms;             ///< Calculated total frame time in milliseconds
    
    uint32_t fps;               ///< Frames per second
} blit_profiler_metrics_t;

/**
 * @brief Initializes the hardware performance counters (DWT).
 */
void blit_profiler_init(void);

/**
 * @brief Resets the cycle counter for a new frame.
 */
void blit_profiler_start_frame(void);

/**
 * @brief Records the end of the logic/update phase.
 */
void blit_profiler_end_logic(void);

/**
 * @brief Records the end of the render phase.
 */
void blit_profiler_end_render(void);

/**
 * @brief Calculates final metrics for the current frame.
 */
void blit_profiler_update(uint32_t frame_count, uint32_t fps);

/**
 * @brief Renders the profiler overlay to the screen.
 * @param fb Pointer to the surface to render on.
 */
void blit_profiler_render(blit_surface_t *fb);

/**
 * @brief Returns the current profiler metrics.
 */
const blit_profiler_metrics_t* blit_profiler_get_metrics(void);

#endif // BLIT_PROFILER_H
