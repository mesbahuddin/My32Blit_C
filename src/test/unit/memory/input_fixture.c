#include "engine/joystick_dpad.h"
#include "../../../platform/bsp/brd/joystick_calibration.h"

uint32_t input_physical, input_stick_state, input_y_bits, input_enabled;

uint32_t input_sample(uint32_t x_bits) {
    union { uint32_t bits; float value; } x = { .bits = x_bits }, y = { .bits = input_y_bits };
    input_stick_state = input_enabled ? blit_joystick_dpad(x.value, y.value, input_stick_state) : 0;
    return input_physical | input_stick_state;
}

joystick_calib_t input_calibration;

uint32_t input_calibration_valid(void) { return joystick_calib_valid(&input_calibration); }
uint32_t input_calibration_checksum(void) { return joystick_calib_checksum(&input_calibration); }
uint32_t input_axis(uint32_t raw) {
    union { float value; uint32_t bits; } result;
    result.value = joystick_calib_axis((float)raw, input_calibration.min_x,
                                      input_calibration.center_x, input_calibration.max_x);
    return result.bits;
}
