#include "brd/input.h"
#include "brd/accelerometer.h"
#include "brd/bq24295.h"
#include "core/adc.h"
#include "bsp_config.h"
#include "engine/input.h"
#include "engine/save.h"
#include <math.h>
#include <string.h>


// Calibration structure definition matching test_calibration.c
typedef struct {
    uint32_t magic;
    uint16_t min_x;
    uint16_t max_x;
    uint16_t min_y;
    uint16_t max_y;
    uint16_t center_x;
    uint16_t center_y;
    float filter_alpha;
    uint8_t input_decoupled; // 0 = coupled, 1 = decoupled
    uint8_t padding[3];
} joystick_calib_t;

// Default calibration settings
static joystick_calib_t calib = {
    .magic = 0xCA1B0002,
    .min_x = 0,
    .max_x = 65535,
    .min_y = 0,
    .max_y = 65535,
    .center_x = 32768,
    .center_y = 32768,
    .filter_alpha = 0.15f,
    .input_decoupled = 0
};

static bool calib_loaded = false;
static float smoothed_x = 32768.0f;
static float smoothed_y = 32768.0f;

void bsp_input_init(void) {
    // GPIOs are already initialized in bsp_init -> init_gpio
    // ADC is initialized separately in bsp_adc_init
    calib_loaded = false;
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

    // Attempt to load calibration from SD card once FS is ready
    if (!calib_loaded) {
        joystick_calib_t temp_calib;
        memset(&temp_calib, 0, sizeof(temp_calib));
        int read_bytes = blit_load_data(&temp_calib, sizeof(temp_calib), -1);
        if (read_bytes >= 24 && (temp_calib.magic == 0xCA1B0001 || temp_calib.magic == 0xCA1B0002)) {
            calib = temp_calib;
            smoothed_x = (float)calib.center_x;
            smoothed_y = (float)calib.center_y;
            blit_input_joystick_dpad_decoupled = (calib.input_decoupled == 1);
            calib_loaded = true;
        }
    }


    // 2. Read Raw Joystick Coordinates & Filter/Normalize
    uint16_t rx = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_X);
    uint16_t ry = bsp_adc_read_raw(ADC_CHANNEL_JOYSTICK_Y);

    // Apply EMA low-pass filter
    smoothed_x = ((float)rx * calib.filter_alpha) + (smoothed_x * (1.0f - calib.filter_alpha));
    smoothed_y = ((float)ry * calib.filter_alpha) + (smoothed_y * (1.0f - calib.filter_alpha));

    // Normalize according to calibrated center, min, and max limits
    float norm_x = 0.0f;
    float norm_y = 0.0f;

    if (smoothed_x < calib.center_x) {
        if (calib.center_x > calib.min_x) {
            norm_x = (smoothed_x - (float)calib.center_x) / (float)(calib.center_x - calib.min_x);
        }
    } else {
        if (calib.max_x > calib.center_x) {
            norm_x = (smoothed_x - (float)calib.center_x) / (float)(calib.max_x - calib.center_x);
        }
    }

    if (smoothed_y < calib.center_y) {
        if (calib.center_y > calib.min_y) {
            norm_y = (smoothed_y - (float)calib.center_y) / (float)(calib.center_y - calib.min_y);
        }
    } else {
        if (calib.max_y > calib.center_y) {
            norm_y = (smoothed_y - (float)calib.center_y) / (float)(calib.max_y - calib.center_y);
        }
    }

    // Apply 1.5x sensitivity scaling (outer deadzone) to reach full output at ~67% physical tilt
    norm_x *= 1.5f;
    norm_y *= 1.5f;


    // Clamp normalized output to [-1.0f, 1.0f]
    if (norm_x < -1.0f) norm_x = -1.0f;
    if (norm_x > 1.0f) norm_x = 1.0f;
    if (norm_y < -1.0f) norm_y = -1.0f;
    if (norm_y > 1.0f) norm_y = 1.0f;

    blit_joystick.x = norm_x;
    blit_joystick.y = -norm_y;

    // 3. Bi-directional Emulation: Simulate DPAD from Joystick with Hysteresis
    if (!blit_input_joystick_dpad_decoupled) {
        bool was_right = (blit_input.buttons.state & BLIT_BUTTON_DPAD_RIGHT) != 0;
        bool was_left  = (blit_input.buttons.state & BLIT_BUTTON_DPAD_LEFT) != 0;
        bool was_down  = (blit_input.buttons.state & BLIT_BUTTON_DPAD_DOWN) != 0;
        bool was_up    = (blit_input.buttons.state & BLIT_BUTTON_DPAD_UP) != 0;

        if (blit_joystick.x > (was_right ? 0.35f : 0.45f)) current_state |= BLIT_BUTTON_DPAD_RIGHT;
        if (blit_joystick.x < (was_left ? -0.35f : -0.45f)) current_state |= BLIT_BUTTON_DPAD_LEFT;
        if (blit_joystick.y > (was_down ? 0.35f : 0.45f))  current_state |= BLIT_BUTTON_DPAD_DOWN;
        if (blit_joystick.y < (was_up ? -0.35f : -0.45f))    current_state |= BLIT_BUTTON_DPAD_UP;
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

void bsp_input_save_calibration(void) {
    calib.magic = 0xCA1B0002;
    calib.input_decoupled = blit_input_joystick_dpad_decoupled ? 1 : 0;
    blit_save_data(&calib, sizeof(calib), -1);
}

