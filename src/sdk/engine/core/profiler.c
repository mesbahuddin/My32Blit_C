#include "profiler.h"
#include "graphics/font.h"
#include "graphics/text.h"
#include "graphics/primitive.h"
#include "stm32h7xx_hal.h"
#include <stdio.h>

static blit_profiler_metrics_t _metrics;
static uint32_t _start_cycles;
static uint32_t _logic_end_cycles;
static uint32_t _render_end_cycles;

void blit_profiler_init(void) {
    /**
     * The STM32H7 has a built-in Data Watchpoint and Trace (DWT) unit.
     * The CYCCNT (Cycle Count) register increments every CPU clock cycle.
     * At 480MHz, this provides sub-nanosecond precision for profiling.
     */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // Enable trace unit
    DWT->CYCCNT = 0;                                // Reset counter
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;           // Start counter
}

void blit_profiler_start_frame(void) {
    _start_cycles = DWT->CYCCNT;
}

void blit_profiler_end_logic(void) {
    _logic_end_cycles = DWT->CYCCNT;
}

void blit_profiler_end_render(void) {
    _render_end_cycles = DWT->CYCCNT;
}

void blit_profiler_update(uint32_t frame_count, uint32_t fps) {
    (void)frame_count; // Unused for now
    
    _metrics.fps = fps;
    
    // Logic cycles: time between start of frame and end of update()
    _metrics.logic_cycles = _logic_end_cycles - _start_cycles;
    
    // Render cycles: time between end of update() and end of display flip
    _metrics.render_cycles = _render_end_cycles - _logic_end_cycles;
    
    // Total cycles: entire frame processing time
    _metrics.total_cycles = _render_end_cycles - _start_cycles;
    
    /**
     * Conversion from Cycles to Milliseconds:
     * ms = (cycles / CPU_Frequency_Hz) * 1000
     * CPU frequency on 32Blit is typically 480,000,000 Hz.
     */
    float cpu_mhz = (float)HAL_RCC_GetSysClockFreq() / 1000000.0f;
    _metrics.logic_ms = (float)_metrics.logic_cycles / cpu_mhz / 1000.0f;
    _metrics.render_ms = (float)_metrics.render_cycles / cpu_mhz / 1000.0f;
    _metrics.total_ms = (float)_metrics.total_cycles / cpu_mhz / 1000.0f;
}

void blit_profiler_render(blit_surface_t *fb) {
    if (!fb) return;

    char buf[64];
    blit_point_t p = blit_point_init(fb->bounds.w - 110, 5);
    
    // Semi-transparent background
    fb->pen = blit_pen_init(0, 0, 0, 150);
    blit_rect_t bg_rect = { p.x - 5, p.y - 5, 105, 55 };
    blit_surface_fill_rect(fb, bg_rect);
    
    fb->pen = blit_pen_init(255, 255, 255, 255);
    
    // FPS
    sprintf(buf, "FPS: %lu", _metrics.fps);
    blit_surface_text(fb, buf, &blit_minimal_font, p, true, BLIT_ALIGN_LEFT);
    p.y += 10;
    
    // Logic
    sprintf(buf, "LOG: %.2fms", _metrics.logic_ms);
    blit_surface_text(fb, buf, &blit_minimal_font, p, true, BLIT_ALIGN_LEFT);
    p.y += 10;
    
    // Render
    sprintf(buf, "REN: %.2fms", _metrics.render_ms);
    blit_surface_text(fb, buf, &blit_minimal_font, p, true, BLIT_ALIGN_LEFT);
    p.y += 10;
    
    // Total Load Bar
    fb->pen = blit_pen_init(100, 100, 100, 255);
    blit_rect_t bar_bg = { p.x, p.y + 2, 90, 4 };
    blit_surface_fill_rect(fb, bar_bg);
    
    // CPU Load Calculation (Target 20ms for 50fps or 10ms for 100fps)
    // Here we just use a 16.6ms target (60fps) as a baseline for the bar
    float load = _metrics.total_ms / 16.6f;
    if (load > 1.0f) load = 1.0f;
    
    fb->pen = (load > 0.9f) ? blit_pen_init(255, 0, 0, 255) : blit_pen_init(0, 255, 0, 255);
    blit_rect_t bar_fill = { p.x, p.y + 2, (int)(load * 90.0f), 4 };
    blit_surface_fill_rect(fb, bar_fill);
}

const blit_profiler_metrics_t* blit_profiler_get_metrics(void) {
    return &_metrics;
}
