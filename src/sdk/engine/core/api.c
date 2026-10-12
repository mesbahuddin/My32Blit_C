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
    /* QSPI asset cache (P2): copies an SD file into QSPI flash at the given
     * offset if not already cached (first-12-bytes checksum compare).
     * Returns 0 on success/already-cached, nonzero on failure. */
    int (*cache_file)(const char *sd_path, uint32_t flash_offset);
    /* P3.3: request a display flip. The app-manager loop normally calls
     * bsp_display_flip() every frame, but SDLPoP blocks inside the game's
     * init() — so the app requests the flip itself. Appended at the end so
     * older .blit games (built against the shorter table) still work. */
    void (*flip)(void);
    /* P3.3: watchdog feed. The game blocks inside init(), so the app feeds
     * the IWDG itself; a hang resets the board after ~15s. */
    void (*wdg_kick)(void);
    /* P4 (b25): drain the USB CDC log ring (see api_log_tick). */
    void (*log_tick)(void);
    /* P5 (b33): live input poll (see api_input_tick). */
    void (*input_tick)(void);
    /* P5 (b39): system menu overlay (see api_menu_*). */
    void (*menu_toggle)(void);
    void (*menu_tick)(void);
    int (*menu_active)(void);
    /* P6: game-PCM audio ring (see api_pcm_*). */
    void (*pcm_push)(const int16_t *samples, int count);
    int (*pcm_fill)(void);
} blit_api_table_t;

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

// API base address 0x0000f800 (ITCM RAM)
#define API_TABLE ((blit_api_table_t *)0x0000f800)
#define API_DATA  ((blit_api_data_t  *)0x0000f900)

extern uint8_t __fb_start;

static uint8_t* api_get_screen_data(void) {
    return &__fb_start;
}

static void api_set_screen_mode(uint32_t mode) {
    blit_set_screen_mode((blit_screen_mode_t)mode);
}

static void api_exit(bool is_error) {
    (void)is_error;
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
    blit_file_close(&f);
    return 0;
}

static uint32_t api_get_file_length(void *fh) {
    if(!fh) return 0;
    return f_size((FIL*)fh);
}

static bool api_is_storage_available(void) {
    return true; 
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
    if (!sd_path || flash_offset >= QSPI_FLASH_TOTAL_SIZE) return -1;

    FIL f;
    if (f_open(&f, sd_path, FA_READ | FA_OPEN_EXISTING) != FR_OK) {
        return -1;
    }
    uint32_t file_size = f_size(&f);

    /* Snapshot the memory-mapped state; read path needs it ON. */
    bool was_mapped = is_qspi_memorymapped();
    if (!was_mapped) qspi_enable_memorymapped_mode();

    /* Checksum compare first 12 bytes to skip re-flashing. */
    uint8_t sd_hdr[12];
    uint8_t flash_hdr[12];
    UINT br = 0;
    bool cached = false;
    if (f_read(&f, sd_hdr, sizeof(sd_hdr), &br) == FR_OK && br == sizeof(sd_hdr)) {
        const uint8_t *fp = (const uint8_t *)(QSPI_FLASH_ADDRESS + flash_offset);
        cached = true;
        for (int i = 0; i < 12; i++) {
            if (fp[i] != sd_hdr[i]) { cached = false; break; }
        }
    }

    if (!cached) {
        qspi_disable_memorymapped_mode();
        for (uint32_t off = 0; off < file_size; off += QSPI_FLASH_SECTOR_SIZE) {
            qspi_sector_erase(flash_offset + off);
        }
        uint8_t *buf = malloc(16 * 1024);
        if (!buf) {
            qspi_enable_memorymapped_mode();
            f_close(&f);
            return -1;
        }
        uint32_t written = 0;
        f_lseek(&f, 0);
        while (written < file_size) {
            uint32_t chunk = file_size - written;
            if (chunk > 16 * 1024) chunk = 16 * 1024;
            if (f_read(&f, buf, chunk, &br) != FR_OK || br != chunk) break;
            qspi_write_buffer(flash_offset + written, buf, chunk);
            written += br;
        }
        free(buf);
        qspi_enable_memorymapped_mode();
        if (written != file_size) {
            f_close(&f);
            return -1;
        }
    }

    (void)flash_hdr;
    f_close(&f);
    return 0;
}

void blit_api_init(void) {
    blit_api_table_t *table = API_TABLE;
    memset(table, 0, sizeof(blit_api_table_t));
    table->version_major = BLIT_API_VERSION_MAJOR;
    table->version_minor = BLIT_API_VERSION_MINOR;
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

    data->vibration = blit_input.vibration;
    
    // Also share master volume
    blit_api_table_t *table = API_TABLE;
    if (table->volume_ptr) {
        *table->volume_ptr = blit_audio_volume;
    }
}
