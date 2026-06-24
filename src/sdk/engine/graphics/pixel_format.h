#ifndef BLIT_PIXEL_FORMAT_H
#define BLIT_PIXEL_FORMAT_H

#include <stdint.h>

typedef enum {
    BLIT_SCREEN_MODE_LORES,
    BLIT_SCREEN_MODE_HIRES,
    BLIT_SCREEN_MODE_HIRES_PALETTE
} blit_screen_mode_t;

typedef enum blit_pixel_format_t {
    BLIT_FORMAT_RGB = 0,    // red, green, blue (8-bits per channel)
    BLIT_FORMAT_RGBA = 1,   // red, green, blue, alpha (8-bits per channel)
    BLIT_FORMAT_P = 2,      // palette entry (8-bits) into attached palette
    BLIT_FORMAT_M = 3,      // mask (8-bits, single channel)
    BLIT_FORMAT_RGB565 = 4, // red (5-bits), green (6-bits), blue (5bits)
    BLIT_FORMAT_BGR555 = 5  // blue (5-bits), green (5-bits), red (5bits)
} blit_pixel_format_t;

static const uint8_t blit_pixel_format_stride[] = {
    3,             // RGB
    4,             // RGBA
    1,             // P
    1,             // M
    2,             // RGB565
    2,             // BGR555
};

typedef enum blit_sprite_transform_t {
    BLIT_TRANSFORM_NONE = 0x00,
    BLIT_TRANSFORM_HORIZONTAL = 0x01,
    BLIT_TRANSFORM_VERTICAL = 0x02,
    BLIT_TRANSFORM_XYSWAP = 0x04,
    BLIT_TRANSFORM_R90 = 0x05,
    BLIT_TRANSFORM_R180 = 0x03,
    BLIT_TRANSFORM_R270 = 0x06
} blit_sprite_transform_t;

typedef enum blit_text_align_t {
    BLIT_ALIGN_LEFT = 0x00,
    BLIT_ALIGN_CENTER_H = 0x04,
    BLIT_ALIGN_RIGHT = 0x08,
    BLIT_ALIGN_TOP = 0x00,
    BLIT_ALIGN_CENTER_V = 0x01,
    BLIT_ALIGN_BOTTOM = 0x02,

    BLIT_ALIGN_TOP_LEFT = BLIT_ALIGN_TOP | BLIT_ALIGN_LEFT,
    BLIT_ALIGN_CENTER_LEFT = BLIT_ALIGN_CENTER_V | BLIT_ALIGN_LEFT,
    BLIT_ALIGN_BOTTOM_LEFT = BLIT_ALIGN_BOTTOM | BLIT_ALIGN_LEFT,
    BLIT_ALIGN_TOP_CENTER = BLIT_ALIGN_TOP | BLIT_ALIGN_CENTER_H,
    BLIT_ALIGN_CENTER_CENTER = BLIT_ALIGN_CENTER_V | BLIT_ALIGN_CENTER_H,
    BLIT_ALIGN_BOTTOM_CENTER = BLIT_ALIGN_BOTTOM | BLIT_ALIGN_CENTER_H,
    BLIT_ALIGN_TOP_RIGHT = BLIT_ALIGN_TOP | BLIT_ALIGN_RIGHT,
    BLIT_ALIGN_CENTER_RIGHT = BLIT_ALIGN_CENTER_V | BLIT_ALIGN_CENTER_H,
    BLIT_ALIGN_BOTTOM_RIGHT = BLIT_ALIGN_BOTTOM | BLIT_ALIGN_RIGHT,
} blit_text_align_t;

#endif // BLIT_PIXEL_FORMAT_H
