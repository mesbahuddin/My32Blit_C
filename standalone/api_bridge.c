/*
 * API bridge for standalone .blit applications.
 * Maps the firmware's API function table to the engine's global symbols.
 *
 * The firmware provides an API table at address 0x0000f800 (DTCM RAM).
 * This bridge reads that table at startup and wires up engine globals
 * and function pointers.
 *
 * Symbols defined here:
 *   - blit_fb:             the screen surface (engine.h declares extern)
 *   - blit_render_ptr:     render function pointer (header reads &blit_render_ptr)
 *   - blit_tick_ptr:       tick function pointer (header reads &blit_tick_ptr)
 *   - blit_now():          reads firmware's timer
 *   - blit_set_screen_mode(): calls through firmware API
 *   - blit_set_screen_palette(): calls through firmware API
 *
 * Symbols provided by linked engine source files (NOT defined here):
 *   - blit_channels[8]:    audio.c
 *   - blit_audio_volume:  audio.c
 *   - blit_input:          input.c
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>

#include "engine/graphics/surface.h"
#include "engine/graphics/pixel_format.h"
#include "engine/audio/audio.h"
#include "engine/input.h"
#include "engine/file.h"

#define BLIT_API_VERSION_MAJOR 1
#define BLIT_API_VERSION_MINOR 0

/* --- Firmware API table layout (matches APIConst in api_private.hpp) --- */
typedef struct {
    uint16_t version_major;
    uint16_t version_minor;
    uint8_t pad[48];
    void *channels_ptr;
    void (*set_screen_mode)(uint32_t mode);
    void (*set_screen_palette)(const void *colours, int num_cols);
    uint32_t (*now)(void);
    uint32_t (*random)(void);
    void (*exit)(bool is_error);
    void (*debug)(const char *message);
    void *(*open_file)(const char *file, int mode);
    int32_t (*read_file)(void *fh, uint32_t offset, uint32_t length, char *buffer);
    int32_t (*write_file)(void *fh, uint32_t offset, uint32_t length, const char *buffer);
    int32_t (*close_file)(void *fh);
    uint32_t (*get_file_length)(void *fh);
    bool (*is_storage_available)(void);
    uint8_t *(*get_screen_data)(void);
    uint32_t *volume_ptr;
    void (*set_framebuffer)(uint8_t *data, uint32_t max_size, uint32_t max_w, uint32_t max_h);
} blit_api_table_t;

/* --- Firmware mutable data (matches APIData in api_private.hpp) --- */
typedef struct {
    uint16_t pad[2];
    uint32_t buttons_state;
    uint32_t buttons_pressed;
    uint32_t buttons_released;
    uint32_t buttons_hack_left;
    uint32_t buttons_hack_right;
    float vibration;
    float joystick_x;
    float joystick_y;
    float tilt_x;
    float tilt_y;
    float tilt_z;
    uint8_t LED_r, LED_g, LED_b, LED_a;
    uint8_t pad2[32];
    void (*message_received)(const uint8_t *data, uint16_t len);
    uint8_t pad3[3];
    bool tick_function_changed;
    uint8_t pad4[3];
} blit_api_data_t;

/*
 * API base address 0x0000f800 (ITCM RAM)
 */
#define API_TABLE ((blit_api_table_t *)0x0000f800)
#define API_DATA  ((blit_api_data_t  *)0x0000f900)

static blit_api_table_t *api;
static blit_api_data_t  *api_data;

static uint8_t  api_screen_mode = 0;

/* --- Global symbols provided by this file --- */

blit_surface_t blit_fb;

/* Forward declarations */
void blit_update_timers(uint32_t time);
void blit_update_tweens(uint32_t time);

extern void init(uint32_t time);
extern int  update(uint32_t time);
extern void render(uint32_t time);

/* --- Engine functions via firmware API --- */

uint32_t blit_now(void) {
    if (api && api->now) return api->now();
    return 0;
}

uint32_t blit_random(void) {
    if (api && api->random) return api->random();
    return 0;
}

void blit_set_screen_mode(blit_screen_mode_t mode) {
    api_screen_mode = (uint8_t)mode;

    if (api && api->set_screen_mode)
        api->set_screen_mode((uint32_t)mode);

    blit_pixel_format_t fmt;
    blit_size_t size;

    switch (mode) {
        case BLIT_SCREEN_MODE_LORES:
            fmt = BLIT_FORMAT_RGB565;
            size = (blit_size_t){160, 120};
            break;
        case BLIT_SCREEN_MODE_HIRES_PALETTE:
            fmt = BLIT_FORMAT_P;
            size = (blit_size_t){320, 240};
            break;
        default:
            fmt = BLIT_FORMAT_RGB565;
            size = (blit_size_t){320, 240};
            break;
    }

    if (api && api->get_screen_data) {
        blit_surface_init(&blit_fb, api->get_screen_data(), fmt, size);
    }
}

void blit_set_screen_palette(const uint8_t *colours, int num_cols) {
    if (api && api->set_screen_palette)
        api->set_screen_palette(colours, num_cols);
}

/* --- Generic File API --- */

void blit_debug(const char *message) {
    if (api && api->debug) api->debug(message);
}

void blit_debugf(const char *fmt, ...) {
    if (!api || !api->debug) return;
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    api->debug(buf);
}

blit_file_t blit_file_open(const char *filename, int mode) {
    blit_file_t f = {NULL, 0};
    if (!api || !api->open_file) return f;
    
    f.fh = api->open_file(filename, mode);
    if (f.fh && api->get_file_length) {
        f.size = api->get_file_length(f.fh);
    }
    return f;
}

void blit_file_close(blit_file_t *file) {
    if (api && api->close_file && file->fh) {
        api->close_file(file->fh);
        file->fh = NULL;
    }
}

int32_t blit_file_read(blit_file_t *file, uint32_t offset, uint32_t length, void *buffer) {
    if (!api || !api->read_file || !file->fh) return -1;
    return api->read_file(file->fh, offset, length, (char *)buffer);
}

int32_t blit_file_write(blit_file_t *file, uint32_t offset, uint32_t length, const void *buffer) {
    if (!api || !api->write_file || !file->fh) return -1;
    return api->write_file(file->fh, offset, length, (const char *)buffer);
}

/* --- Persistent Storage --- */

bool blit_save_data(const void *data, uint32_t size, int slot) {
    (void)slot;
    if (!api || !api->open_file || !api->write_file || !api->close_file) return false;
    
    void *fh = api->open_file("save.dat", 2); // 2 = Write
    if (!fh) return false;
    
    int32_t written = api->write_file(fh, 0, size, (const char *)data);
    api->close_file(fh);
    
    return (uint32_t)written == size;
}

bool blit_load_data(void *data, uint32_t size, int slot) {
    (void)slot;
    if (!api || !api->open_file || !api->read_file || !api->close_file) return false;

    void *fh = api->open_file("save.dat", 1); // 1 = Read
    if (!fh) return false;

    int32_t read = api->read_file(fh, 0, size, (char *)data);
    api->close_file(fh);

    return (uint32_t)read == size;
}

/* --- Tick wrapper: syncs firmware input before calling game's update --- */

int tick_wrapper(uint32_t time) {
    static uint32_t last_state = 0;
    if (api_data) {
        blit_input.buttons.state   = api_data->buttons_state;
        
        uint32_t changed = blit_input.buttons.state ^ last_state;
        blit_input.buttons.pressed  = changed & blit_input.buttons.state;
        blit_input.buttons.released = changed & last_state;
        last_state = blit_input.buttons.state;

        blit_input.joystick.x       = api_data->joystick_x; 
        blit_input.joystick.y       = api_data->joystick_y;
        blit_input.tilt.x          = api_data->tilt_x;
        blit_input.tilt.y          = api_data->tilt_y;
        blit_input.tilt.z          = api_data->tilt_z;
        blit_input.vibration       = api_data->vibration;
    }

    blit_update_timers(time);
    blit_update_tweens(time);

    return update(time);
}


/* --- Init bridge (called from startup_user.S do_init) --- */

extern blit_audio_channel_t *blit_channels;
extern uint32_t *blit_audio_volume_ptr;

bool c_do_init(void) {
    api      = API_TABLE;
    api_data = API_DATA;

    if (api->version_major != BLIT_API_VERSION_MAJOR)
        return false;

    // Link standalone channels and volume to firmware
    if (api->channels_ptr) {
        blit_channels = (blit_audio_channel_t *)api->channels_ptr;
    }
    if (api->volume_ptr) {
        blit_audio_volume_ptr = (uint32_t *)api->volume_ptr;
    }

    memset(&blit_input, 0, sizeof(blit_input));

    blit_set_screen_mode(BLIT_SCREEN_MODE_LORES);

    init(0);
    return true;
}

void _exit(int code) {
    if (api && api->exit) api->exit(code != 0);
    while (1) {}
}
