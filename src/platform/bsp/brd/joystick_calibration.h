#ifndef BSP_JOYSTICK_CALIBRATION_H
#define BSP_JOYSTICK_CALIBRATION_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>

/* Board-owned little-endian record. Never stored in a game's save slot. */
typedef struct {
    uint32_t magic;
    uint16_t min_x, max_x, min_y, max_y, center_x, center_y;
    float filter_alpha;
    uint8_t input_decoupled;
    uint8_t reserved[3];
    uint32_t checksum;
} joystick_calib_t;

#define JOYSTICK_CALIB_MAGIC 0xCA1B0003u
_Static_assert(sizeof(joystick_calib_t) == 28, "Calibration record layout");
_Static_assert(offsetof(joystick_calib_t, checksum) == 24, "Calibration checksum layout");

static inline uint32_t joystick_calib_checksum(const joystick_calib_t *c) {
    const uint8_t *p = (const uint8_t *)c;
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned i = 0; i < offsetof(joystick_calib_t, checksum); ++i) {
        crc ^= p[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

static inline bool joystick_calib_valid(const joystick_calib_t *c) {
    return c->magic == JOYSTICK_CALIB_MAGIC &&
        c->min_x < c->center_x && c->center_x < c->max_x &&
        c->min_y < c->center_y && c->center_y < c->max_y &&
        isfinite(c->filter_alpha) && c->filter_alpha >= 0.01f && c->filter_alpha <= 1.0f &&
        c->input_decoupled <= 1 && !c->reserved[0] && !c->reserved[1] && !c->reserved[2] &&
        c->checksum == joystick_calib_checksum(c);
}

/* Apply the existing sensitivity, then a continuous per-axis center deadzone. */
static inline float joystick_calib_axis(float raw, uint16_t min, uint16_t center, uint16_t max) {
    float value = (raw - center) / (raw < center ? (float)(center - min) : (float)(max - center));
    value *= 1.5f;
    if (value > 1.0f) value = 1.0f;
    if (value < -1.0f) value = -1.0f;
    const float deadzone = 0.15f;
    if (fabsf(value) <= deadzone) return 0.0f;
    return (value + (value < 0.0f ? deadzone : -deadzone)) / (1.0f - deadzone);
}

#endif
