#include "engine/joystick_dpad.h"

uint32_t input_physical, input_stick_state, input_y_bits, input_enabled;

uint32_t input_sample(uint32_t x_bits) {
    union { uint32_t bits; float value; } x = { .bits = x_bits }, y = { .bits = input_y_bits };
    input_stick_state = input_enabled ? blit_joystick_dpad(x.value, y.value, input_stick_state) : 0;
    return input_physical | input_stick_state;
}
