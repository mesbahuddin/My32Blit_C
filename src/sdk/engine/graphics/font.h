#ifndef BLIT_FONT_H
#define BLIT_FONT_H

#include <stdint.h>

typedef struct blit_font_t {
    const uint8_t *data;
    const uint8_t *char_w_variable;
    uint8_t char_w, char_h;
    uint8_t spacing_y;
} blit_font_t;

extern const blit_font_t blit_outline_font;
extern const blit_font_t blit_fat_font;
extern const blit_font_t blit_minimal_font;

#endif // BLIT_FONT_H
