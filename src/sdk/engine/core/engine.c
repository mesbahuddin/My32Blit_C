#include "engine.h"
#include "audio/audio.h"
#include "brd/display.h"
#include "core/rng.h"
#include "logger/logger.h"
#include "ff.h"
#include <stdlib.h>
#include <string.h>

static char _launch_path[256];

/* DWT cycle counter for blit_now_us() */
#define CPU_MHZ 480
static void dwt_init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    DWT->CYCCNT = 0;
}

blit_surface_t blit_fb;

void blit_engine_init(void) {
    dwt_init();
    uint8_t *fb_ptr = bsp_display_get_framebuffer();
    blit_surface_init(&blit_fb, (uint8_t *)fb_ptr, BLIT_FORMAT_RGB565, (blit_size_t){320, 240});
    LOG_INFO("ENGINE", "Init: fb=%p fmt=RGB565 size=320x240", fb_ptr);
    blit_audio_init();
    srand(blit_now());
}

void blit_set_screen_mode(blit_screen_mode_t mode) {
    blit_pixel_format_t fmt;
    blit_size_t size;

    switch (mode) {
        case BLIT_SCREEN_MODE_LORES:
            fmt = BLIT_FORMAT_RGB565;
            size = blit_size_init(160, 120);
            break;
        case BLIT_SCREEN_MODE_HIRES_PALETTE:
            fmt = BLIT_FORMAT_P;
            size = blit_size_init(320, 240);
            break;
        case BLIT_SCREEN_MODE_HIRES:
        default:
            fmt = BLIT_FORMAT_RGB565;
            size = blit_size_init(320, 240);
            break;
    }

    LOG_INFO("ENGINE", "Set mode=%d fmt=%d size=%dx%d", mode, fmt, size.w, size.h);
    bsp_display_set_mode(mode, fmt);
    blit_surface_init(&blit_fb, bsp_display_get_framebuffer(), fmt, size);
    LOG_INFO("ENGINE", "Surface reinit: pbf=%p pgf=%p", (void *)blit_fb.pbf, (void *)blit_fb.pgf);
}

void blit_set_screen_palette(const uint8_t *colours, int num_cols) {
    bsp_display_set_palette(colours, num_cols);
}

uint32_t blit_now(void) {
    return HAL_GetTick();
}

uint32_t blit_now_us(void) {
    return DWT->CYCCNT / CPU_MHZ;
}

uint32_t blit_random(void) {
    return bsp_rng_get();
}

const char *blit_get_launch_path(void) {
    return _launch_path;
}

void blit_set_launch_path(const char *path) {
    strncpy(_launch_path, path, sizeof(_launch_path) - 1);
    _launch_path[sizeof(_launch_path) - 1] = '\0';
}

#define DFU_MAGIC_ADDR  ((volatile uint32_t *)0x2001FFFC)
#define DFU_MAGIC_VALUE 0xCAFEBABE

void blit_enter_dfu(void) {
    *DFU_MAGIC_ADDR = DFU_MAGIC_VALUE;
    NVIC_SystemReset();
}
