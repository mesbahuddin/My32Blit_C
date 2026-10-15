#include "brd/input.h"
#include "brd/accelerometer.h"
#include "brd/bq24295.h"
#include "core/adc.h"
#include "bsp_config.h"
#include "engine/input.h"
#include "engine/joystick_dpad.h"
#include "brd/joystick_calibration.h"
#include "ff.h"
#include "logger/logger.h"
#include <math.h>
#include <string.h>


// Default calibration settings
static joystick_calib_t calib = {
    .magic = JOYSTICK_CALIB_MAGIC,
    .min_x = 0,
    .max_x = 65535,
    .min_y = 0,
    .max_y = 65535,
    .center_x = 32768,
    .center_y = 32768,
    .filter_alpha = 0.15f,
    .input_decoupled = 0
};

static uint32_t joystick_dpad_state = 0;
static float smoothed_x = 32768.0f;
static float smoothed_y = 32768.0f;

void bsp_input_init(void) {
    joystick_dpad_state = 0;
    // GPIOs are already initialized in bsp_init -> init_gpio
    // ADC is initialized separately in bsp_adc_init
    smoothed_x = 32768.0f;
    smoothed_y = 32768.0f;
}

void bsp_input_update(void) {
    uint32_t current_state = 0;

    // 1. Read Physical DPAD (Active Low)
    if (HAL_GPIO_ReadPin(DPAD_UP_GPIO_Port, DPAD_UP_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_DPAD_UP;
    if (HAL_GPIO_ReadPin(DPAD_DOWN_GPIO_Port, DPAD_DOWN_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_DPAD_DOWN;
    if (HAL_GPIO_ReadPin(DPAD_LEFT_GPIO_Port, DPAD_LEFT_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_DPAD_LEFT;
    if (HAL_GPIO_ReadPin(DPAD_RIGHT_GPIO_Port, DPAD_RIGHT_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_DPAD_RIGHT;

    // Read Action Buttons (Active Low)
    if (HAL_GPIO_ReadPin(BTN_A_GPIO_Port, BTN_A_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_A;
    if (HAL_GPIO_ReadPin(BTN_B_GPIO_Port, BTN_B_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_B;
    if (HAL_GPIO_ReadPin(BTN_X_GPIO_Port, BTN_X_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_X;
    if (HAL_GPIO_ReadPin(BTN_Y_GPIO_Port, BTN_Y_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_Y;

    // Read System Buttons
    if (HAL_GPIO_ReadPin(BTN_MENU_GPIO_Port, BTN_MENU_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_MENU;
    if (HAL_GPIO_ReadPin(BTN_HOME_GPIO_Port, BTN_HOME_Pin) == GPIO_PIN_SET) current_state |= BLIT_BUTTON_HOME; // Active High
    if (HAL_GPIO_ReadPin(JOYSTICK_BUTTON_GPIO_Port, JOYSTICK_BUTTON_Pin) == GPIO_PIN_RESET) current_state |= BLIT_BUTTON_JOYSTICK;

    // 2. Read Raw Joystick Coordinates & Filter/Normalize
    uint16_t rx = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t ry = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);

    // Apply EMA low-pass filter
    smoothed_x = ((float)rx * calib.filter_alpha) + (smoothed_x * (1.0f - calib.filter_alpha));
    smoothed_y = ((float)ry * calib.filter_alpha) + (smoothed_y * (1.0f - calib.filter_alpha));

    blit_joystick.x = joystick_calib_axis(smoothed_x, calib.min_x, calib.center_x, calib.max_x);
    blit_joystick.y = -joystick_calib_axis(smoothed_y, calib.min_y, calib.center_y, calib.max_y);

    // 3. Bi-directional Emulation: Simulate DPAD from Joystick with Hysteresis
    if (!blit_input_joystick_dpad_decoupled) {
        joystick_dpad_state = blit_joystick_dpad(blit_joystick.x, blit_joystick.y, joystick_dpad_state);
        current_state |= joystick_dpad_state;
    } else {
        joystick_dpad_state = 0;
    }


    // 4. Update Buttons (Processes transitions and debouncing)
    blit_input_update(current_state);

    // 5. Bi-directional Emulation: Simulate Joystick from DPAD (if physical stick is centered)
    if (!blit_input_joystick_dpad_decoupled) {
        if (fabsf(blit_joystick.x) < 0.15f && fabsf(blit_joystick.y) < 0.15f) {
            if (current_state & BLIT_BUTTON_DPAD_RIGHT) blit_joystick.x = 1.0f;
            if (current_state & BLIT_BUTTON_DPAD_LEFT)  blit_joystick.x = -1.0f;
            if (current_state & BLIT_BUTTON_DPAD_DOWN)  blit_joystick.y = 1.0f;
            if (current_state & BLIT_BUTTON_DPAD_UP)    blit_joystick.y = -1.0f;
        }
    }

    // 6. Update Tilt (Accelerometer)
    blit_tilt = bsp_accelerometer_get_tilt();

    // 7. Update Battery (ADC3 Channel 1) — feed raw voltage into smoothing filter
    float raw_bat = bsp_adc_read_normalized(ADC_CHANNEL_BATTERY);
    float raw_voltage = raw_bat * 6.6f;
    bsp_battery_update_voltage(raw_voltage);
    blit_battery_voltage = bsp_battery_get_voltage(); // smoothed
}

#define CALIB_PATH "/settings/joystick.cal"
#define CALIB_BACKUP "/settings/joystick.bak"
#define CALIB_TEMP "/settings/joystick.tmp"

static bool read_calibration(const char *path, joystick_calib_t *record) {
    FIL file;
    UINT count = 0;
    if (f_open(&file, path, FA_READ) != FR_OK) return false;
    bool ok = f_size(&file) == sizeof(*record) &&
        f_read(&file, record, sizeof(*record), &count) == FR_OK && count == sizeof(*record);
    if (f_close(&file) != FR_OK) ok = false;
    return ok && joystick_calib_valid(record);
}

void bsp_input_load_calibration(void) {
    joystick_calib_t record;
    if (read_calibration(CALIB_PATH, &record) || read_calibration(CALIB_BACKUP, &record)) {
        calib = record;
        smoothed_x = calib.center_x;
        smoothed_y = calib.center_y;
        blit_input_joystick_dpad_decoupled = calib.input_decoupled == 1;
        LOG_INFO("INPUT", "Loaded board stick center %u,%u", calib.center_x, calib.center_y);
    } else {
        LOG_INFO("INPUT", "No valid board calibration; use System Menu / Stick Center");
    }
}

static bool write_calibration(joystick_calib_t *record) {
    record->magic = JOYSTICK_CALIB_MAGIC;
    record->checksum = joystick_calib_checksum(record);
    if (!joystick_calib_valid(record)) return false;
    FRESULT result = f_mkdir("/settings");
    if (result != FR_OK && result != FR_EXIST) return false;
    FIL file;
    UINT count = 0;
    if (f_open(&file, CALIB_TEMP, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) return false;
    bool ok = f_write(&file, record, sizeof(*record), &count) == FR_OK && count == sizeof(*record);
    if (f_close(&file) != FR_OK) ok = false;
    joystick_calib_t check;
    if (!ok || !read_calibration(CALIB_TEMP, &check)) return false;

    /* Keep the previous valid record until the staged replacement is complete.
     * FAT rename is not a guarantee of power-loss atomicity; load can use .bak. */
    if (read_calibration(CALIB_PATH, &check)) {
        result = f_unlink(CALIB_BACKUP);
        if (result != FR_OK && result != FR_NO_FILE) return false;
        if (f_rename(CALIB_PATH, CALIB_BACKUP) != FR_OK) return false;
    } else {
        result = f_unlink(CALIB_PATH);
        if (result != FR_OK && result != FR_NO_FILE) return false;
    }
    if (f_rename(CALIB_TEMP, CALIB_PATH) != FR_OK) return false;
    calib = *record;
    LOG_INFO("INPUT", "Saved board stick center %u,%u", calib.center_x, calib.center_y);
    return true;
}

bool bsp_input_save_calibration(void) {
    joystick_calib_t record = calib;
    record.input_decoupled = blit_input_joystick_dpad_decoupled ? 1 : 0;
    return write_calibration(&record);
}

bool bsp_input_capture_center(void) {
    /* Explicit user action with the stick released; never auto-center at boot. */
    uint32_t sum_x = 0, sum_y = 0;
    uint16_t low_x = 65535, low_y = 65535, high_x = 0, high_y = 0;
    for (unsigned i = 0; i < 32; ++i) {
        uint16_t x = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
        uint16_t y = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);
        sum_x += x; sum_y += y;
        if (x < low_x) low_x = x;
        if (x > high_x) high_x = x;
        if (y < low_y) low_y = y;
        if (y > high_y) high_y = y;
        HAL_Delay(2);
    }
    /* Reject movement/noisy capture and endpoints, which cannot be a center. */
    if (high_x - low_x > 2048 || high_y - low_y > 2048) return false;
    joystick_calib_t record = calib;
    record.center_x = (uint16_t)(sum_x / 32);
    record.center_y = (uint16_t)(sum_y / 32);
    if (record.center_x < record.min_x + 4096u || record.center_x + 4096u > record.max_x ||
        record.center_y < record.min_y + 4096u || record.center_y + 4096u > record.max_y) return false;
    record.input_decoupled = blit_input_joystick_dpad_decoupled ? 1 : 0;
    if (!write_calibration(&record)) return false;
    smoothed_x = calib.center_x;
    smoothed_y = calib.center_y;
    joystick_dpad_state = 0;
    return true;
}
