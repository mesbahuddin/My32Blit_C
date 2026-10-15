#include "engine/api_abi.h"
#include "engine/save.h"
#include "engine/app_manager.h"
#include <math.h>
#include "flash_storage.h"
#include "api.h"
#include "engine.h"
#include "input.h"
#include "bsp.h"
#include "blit_executable.h"
#include "brd/accelerometer.h"
#include "core/rng.h"
#include "file.h"
#include "ff.h"
#include "usbd_cdc_if.h"
#include "usb/usb_manager.h"
#include "core/i2c_manager.h"
#include "core/quadspi.h"
#include "brd/display.h"
#include "brd/input.h"
#include "menu_system.h"
#include "logger/logger.h"
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>

extern blit_audio_channel_t *blit_channels;
extern uint32_t blit_audio_volume;

extern uint8_t __fb_start;

static uint8_t* api_get_screen_data(void) {
    return &__fb_start;
}

static void api_set_screen_mode(uint32_t mode) {
    blit_set_screen_mode((blit_screen_mode_t)mode);
}

static void api_exit(bool is_error) {
    (void)is_error;
    blit_app_manager_prepare_exit();
    NVIC_SystemReset();
}

static void *api_open_file(const char *file, int mode) {
    blit_file_t f = blit_file_open(file, mode);
    return f.fh;
}

static int32_t api_read_file(void *fh, uint32_t offset, uint32_t length, char *buffer) {
    blit_file_t f = {fh, 0};
    return blit_file_read(&f, offset, length, buffer);
}

static int32_t api_write_file(void *fh, uint32_t offset, uint32_t length, const char *buffer) {
    blit_file_t f = {fh, 0};
    return blit_file_write(&f, offset, length, (void*)buffer);
}

static int32_t api_close_file(void *fh) {
    blit_file_t f = {fh, 0};
    return blit_file_close_checked(&f) ? 0 : -1;
}

static uint32_t api_get_file_length(void *fh) {
    if(!fh) return 0;
    return f_size((FIL*)fh);
}

static bool api_is_storage_available(void) {
    extern bool bsp_sd_card_is_mounted(void);
    return bsp_sd_card_is_mounted();
}

static void api_debug(const char *message) {
    LOG_INFO("GAME", "%s", message);
}

void blit_debug(const char *message) {
    api_debug(message);
}

void blit_debugf(const char *fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    LOG_INFO("GAME", "%s", buf);
}

/* --- CDC serial bridge --- */

bool blit_cdc_enabled(void) {
    return bsp_usb_get_mode() == USB_MODE_CDC;
}

void blit_cdc_write(const uint8_t *data, uint16_t len) {
    bsp_usb_cdc_transmit((uint8_t *)data, len);
}

uint16_t blit_cdc_read(uint8_t *data, uint16_t max_len) {
    (void)data; (void)max_len;
    return 0; // CDC read not yet wired in the USB stack
}

/* --- I2C bridge --- */

bool blit_i2c_send(uint8_t addr, uint8_t reg, const uint8_t *data, uint16_t len) {
    return bsp_i2c_user_send(addr, reg, data, len);
}

bool blit_i2c_receive(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t len) {
    return bsp_i2c_user_receive(addr, reg, data, len);
}

static uint32_t api_random(void) {
    return bsp_rng_get();
}

/* P3.3: display flip requested by the app (see blit_api_table_t.flip).
 * Runs the same bsp_display_flip the app-manager loop uses — enables the
 * vblank chain and blocks until the DMA2D copy + CLUT load complete. */
static void api_flip(void) {
    bsp_display_flip();
}

/* P3.3: watchdog feed (see blit_api_table_t.wdg_kick). */
static void api_wdg_kick(void) {
    bsp_watchdog_kick();
}

/* P4 (b25): USB log ring drain. The game blocks inside init(), so the
 * firmware's main loop never runs and log_sink_usb_tick() (inside
 * bsp_usb_tick) never drains the 4 KB CDC ring — after the boot burst the
 * ring fills and every log (incl. the FPS reports) is dropped (HW: logs
 * stop at IMG_Load(icon.png)). The app calls this from its present path;
 * during a .blit game msc_switch_enabled is false, so bsp_usb_tick only
 * drains the log ring and returns. */
static void api_log_tick(void) {
    bsp_usb_tick();
}

/* P5 (b33): live input poll. The game blocks inside init(), so the
 * firmware's main loop never runs bsp_input_update — the API buttons_state
 * is frozen at the launcher's last poll (HW: A stuck at 0x10 the entire
 * game, so no button press ever reached the game and the level-0 demo
 * played forever). The app calls this from its input poll; it reads the
 * GPIOs into blit_input, then syncs the API data block the app reads. */
static void api_input_tick(void) {
    bsp_input_update();
    blit_api_update();
}

/* P5 (b39): drive the firmware's system menu from the app. The menu's
 * update/render normally run in the app-manager loop, which is blocked
 * inside the game's init() — the app toggles it on HOME and ticks it from
 * the present path (a no-op while inactive). Gives the game the same
 * overlay menu as the launcher (volume/brightness/screenshot/exit). */
static void api_menu_toggle(void) {
    blit_menu_system_toggle();
}
static void api_menu_tick(void) {
    blit_menu_system_update();
    blit_menu_system_render(&blit_fb);
}
static int api_menu_active(void) {
    return blit_menu_system_is_active();
}

/* P6: game-PCM audio ring. The SDL shim pushes SDLPoP's mixed audio
 * (22050 Hz mono 16-bit); the TIM6 ISR pops it in blit_get_audio_frame. */
static void api_pcm_push(const int16_t *samples, int count) {
    blit_audio_pcm_push(samples, count);
}
static int api_pcm_fill(void) {
    return blit_audio_pcm_fill();
}

/*
 * api_cache_file — copy an SD file into QSPI flash at flash_offset if not
 * already cached. Mirrors the DOOM WAD caching in launcher_menu.c, exposed
 * to standalone apps so they can cache their own assets (P2).
 */
static int api_cache_file(const char *sd_path, uint32_t flash_offset) {
    return flash_cache_file(sd_path, flash_offset) ? 0 : -1;
}

static bool api_apply_outputs(float vibration, float backlight, uint32_t rgba) {
    bool valid = isfinite(vibration) && isfinite(backlight);
    if (!isfinite(vibration)) vibration = 0;
    if (!isfinite(backlight)) backlight = 1;
    blit_vibration = vibration < 0 ? 0 : vibration > 1 ? 1 : vibration;
    blit_backlight = backlight < 0 ? 0 : backlight > 1 ? 1 : backlight;
    blit_LED = (blit_pen_t){rgba & 255u, (rgba >> 8) & 255u, (rgba >> 16) & 255u, (rgba >> 24) & 255u};
    bsp_sync_outputs();
    return valid;
}
bool blit_outputs_commit(void) { bsp_sync_outputs(); return true; }
bool blit_api_has_capability(uint32_t capability) {
    return blit_api_extension_has(API_TABLE, capability);
}

void blit_api_init(void) {
    blit_api_table_t *table = API_TABLE;
    memset(table, 0, sizeof(blit_api_table_t));
    table->version_major = BLIT_API_VERSION_MAJOR;
    table->version_minor = BLIT_API_DIAGNOSTICS_MINOR;
    table->channels_ptr = blit_channels;
    table->volume_ptr = &blit_audio_volume;
    table->now = blit_now;
    table->random = api_random;
    table->set_screen_mode = api_set_screen_mode;
    table->set_screen_palette = (void (*)(const void *, int))blit_set_screen_palette;
    table->get_screen_data = api_get_screen_data;
    table->exit = api_exit;
    table->open_file = api_open_file;
    table->read_file = api_read_file;
    table->write_file = api_write_file;
    table->close_file = api_close_file;
    table->get_file_length = api_get_file_length;
    table->is_storage_available = api_is_storage_available;
    table->debug = api_debug;
    table->cache_file = api_cache_file;
    table->flip = api_flip;
    table->wdg_kick = api_wdg_kick;
    table->log_tick = api_log_tick;
    table->input_tick = api_input_tick;
    table->menu_toggle = api_menu_toggle;
    table->menu_tick = api_menu_tick;
    table->menu_active = api_menu_active;
    table->pcm_push = api_pcm_push;
    table->pcm_fill = api_pcm_fill;
    table->extension_magic = BLIT_API_EXTENSION_MAGIC;
    table->table_bytes = sizeof(*table);
    table->capabilities = BLIT_CAP_SAVES | BLIT_CAP_OUTPUTS | BLIT_CAP_DIAGNOSTICS;
    table->set_save_identity = blit_set_save_identity;
    table->save_data = blit_save_data;
    table->load_data = blit_load_data;
    table->remove_save = blit_remove_save;
    table->apply_outputs = api_apply_outputs;
    table->get_save_path = blit_get_save_path;
    table->get_diagnostics = blit_get_runtime_diagnostics;

    memset(API_DATA, 0, sizeof(blit_api_data_t));
}

void blit_api_update(void) {
    blit_api_data_t *data = API_DATA;
    data->buttons_state = blit_input.buttons.state;
    data->buttons_pressed = blit_input.buttons.pressed;
    data->buttons_released = blit_input.buttons.released;
    data->joystick_x = blit_input.joystick.x;
    data->joystick_y = blit_input.joystick.y;
    
    // FETCH NEW TILT DATA FROM HARDWARE
    blit_vec3_t tilt = bsp_accelerometer_get_tilt();
    data->tilt_x = tilt.x;
    data->tilt_y = tilt.y;
    data->tilt_z = tilt.z;

    /* Legacy data prefix remains readable; new apps publish requests through
     * apply_outputs. Input publication never consumes or replaces app requests. */
    data->vibration = blit_input.vibration;
    
    // Also share master volume
    blit_api_table_t *table = API_TABLE;
    if (table->volume_ptr) {
        *table->volume_ptr = blit_audio_volume;
    }
}
