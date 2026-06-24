#include "input.h"
#include <math.h>

bool blit_input_joystick_dpad_decoupled = false;

// Global unified input state
blit_input_t blit_input = {

    .buttons = {0, 0, 0, 0},
    .joystick = {0.0f, 0.0f},
    .tilt = {0.0f, 0.0f, 0.0f},
    .vibration = 0.0f,
    .backlight = 1.0f,
    .battery_voltage = 0.0f,
    .LED = {0, 0, 0, 255}
};

// Debouncing state
static uint8_t debounce_counters[32] = {0};
#define DEBOUNCE_THRESHOLD 3

void blit_input_update(uint32_t raw_state) {
    uint32_t debounced_state = 0;
    blit_input.buttons.raw = raw_state;

    // Process each of the 32 possible button bits
    for (int i = 0; i < 32; i++) {
        bool is_down = (raw_state & (1 << i)) != 0;
        bool was_down = (blit_input.buttons.state & (1 << i)) != 0;

        if (is_down == was_down) {
            debounce_counters[i] = 0;
        } else {
            debounce_counters[i]++;
            if (debounce_counters[i] >= DEBOUNCE_THRESHOLD) {
                was_down = is_down;
                debounce_counters[i] = 0;
            }
        }

        if (was_down) {
            debounced_state |= (1 << i);
        }
    }

    // Update transitions
    blit_input.buttons.pressed = debounced_state & ~blit_input.buttons.state;
    blit_input.buttons.released = ~debounced_state & blit_input.buttons.state;
    blit_input.buttons.state = debounced_state;

    // Apply Joystick Deadzone
    if (fabsf(blit_input.joystick.x) < BLIT_JOYSTICK_DEADZONE) blit_input.joystick.x = 0.0f;
    if (fabsf(blit_input.joystick.y) < BLIT_JOYSTICK_DEADZONE) blit_input.joystick.y = 0.0f;
}

bool blit_buttons_state(uint32_t button) {
    return (blit_input.buttons.state & button) != 0;
}

bool blit_buttons_pressed(uint32_t button) {
    return (blit_input.buttons.pressed & button) != 0;
}

bool blit_buttons_released(uint32_t button) {
    return (blit_input.buttons.released & button) != 0;
}
