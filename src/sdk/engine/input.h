#ifndef BLIT_INPUT_H
#define BLIT_INPUT_H

#include <stdint.h>
#include <stdbool.h>
#include "types/vec2.h"
#include "types/vec3.h"
#include "graphics/color.h"

/**
 * @brief 32blit button flag definitions
 */
typedef enum {
    BLIT_BUTTON_DPAD_LEFT = 1,
    BLIT_BUTTON_DPAD_RIGHT = 2,
    BLIT_BUTTON_DPAD_UP = 4,
    BLIT_BUTTON_DPAD_DOWN = 8,
    BLIT_BUTTON_A = 16,
    BLIT_BUTTON_B = 32,
    BLIT_BUTTON_X = 64,
    BLIT_BUTTON_Y = 128,
    BLIT_BUTTON_MENU = 256,
    BLIT_BUTTON_HOME = 512,
    BLIT_BUTTON_JOYSTICK = 1024
} blit_button_t;

/**
 * @brief Structure tracking button state transitions with debouncing
 */
typedef struct {
    uint32_t state;     /// Current debounced button flags
    uint32_t pressed;   /// Buttons pressed since last update
    uint32_t released;  /// Buttons released since last update
    uint32_t raw;       /// Raw unfiltered hardware flags
} blit_button_state_t;

/**
 * @brief Unified Input Structure (Official SDK Style)
 */
typedef struct {
    blit_button_state_t buttons;
    blit_vec2_t joystick;
    blit_vec3_t tilt;
    float vibration;
    float backlight;
    float battery_voltage;
    blit_pen_t LED;
} blit_input_t;

// --- Input Constants ---
#define BLIT_JOYSTICK_DEADZONE 0.15f

// --- Global Input State ---
extern blit_input_t blit_input;

// Legacy Shorthands (Optional, for compatibility)
#define blit_buttons  blit_input.buttons
#define blit_joystick blit_input.joystick
#define blit_tilt     blit_input.tilt
#define blit_vibration blit_input.vibration
#define blit_backlight blit_input.backlight
#define blit_battery_voltage blit_input.battery_voltage
#define blit_LED      blit_input.LED

/**
 * @brief Main engine input processing. Call once per frame.
 * @param raw_state The current raw button flags from BSP
 */
void blit_input_update(uint32_t raw_state);

/**
 * @brief Check if a button is currently held down
 */
bool blit_buttons_state(uint32_t button);

/**
 * @brief Check if a button was just pressed this frame
 */
bool blit_buttons_pressed(uint32_t button);

/**
 * @brief Check if a button was just released this frame
 */
bool blit_buttons_released(uint32_t button);

/* Publish requested vibration/LED/backlight; false when unsupported. */
bool blit_outputs_commit(void);

extern bool blit_input_joystick_dpad_decoupled;

#endif // BLIT_INPUT_H

