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
