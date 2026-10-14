#ifndef BLIT_SPRITE_DECODE_H
#define BLIT_SPRITE_DECODE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t width, height, palette_count;
    uint32_t total_size, pixel_count;
    const uint8_t *palette, *pixels;
    size_t encoded_size;
    uint8_t encoding, bits;
} blit_sprite_view_t;

/* Size is the complete SPRITE byte count, including its 12-byte prefix. */
bool blit_sprite_parse(const uint8_t *data, size_t length, blit_sprite_view_t *view);
/* A null output validates the stream without allocating. */
bool blit_sprite_decode(const blit_sprite_view_t *view, uint8_t *output, size_t capacity);
#endif
