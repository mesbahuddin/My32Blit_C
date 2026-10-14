#ifndef BLIT_SURFACE_H
#define BLIT_SURFACE_H

#include <stdint.h>
#include <stddef.h>
#include "../types/pen.h"
#include "../types/size.h"
#include "../types/rect.h"
#include "../types/point.h"
#include "pixel_format.h"

typedef struct blit_surface_t blit_surface_t;

typedef void (*blit_pen_blend_func_t)(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);
typedef void (*blit_blit_blend_func_t)(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);
typedef blit_pen_t (*blit_pen_get_func_t)(const blit_surface_t *surf, uint32_t off);

struct blit_surface_t {
    uint8_t *data;
    blit_size_t bounds;
    blit_rect_t clip;
    uint8_t alpha;
    blit_pen_t pen;
    blit_pixel_format_t format;
    uint8_t pixel_stride;
    uint16_t row_stride;
    blit_surface_t *mask;
    blit_pen_t *palette;
    blit_surface_t *sprites;
    uint8_t transparent_index;
    uint8_t sprite_size;

    blit_pen_blend_func_t pbf;
    blit_blit_blend_func_t bbf;
    blit_pen_get_func_t pgf;
    uint8_t *owned_data; /* Decoded PK/RL pixels; null for borrowed RW pixels. */
};

void blit_surface_init(blit_surface_t *s, uint8_t *data, blit_pixel_format_t format, blit_size_t bounds);

/**
 * @brief  Loads a surface from a packed binary asset (SPRITE format).
 * @param  s      Surface structure to fill.
 * @param  data   Pointer to the SPRITE asset data.
 * @note   Trusted embedded assets only: reads the declared size from the header.
 *         Use the sized API for file/network data. Unload before reloading.
 */
void blit_surface_load(blit_surface_t *s, const uint8_t *data);
bool blit_surface_load_sized(blit_surface_t *s, const uint8_t *data, size_t length);
/* Releases only decoded pixels; palette and RW pixels remain borrowed. */
void blit_surface_unload(blit_surface_t *s);

void blit_surface_clear(blit_surface_t *s);
void blit_surface_pixel(blit_surface_t *s, blit_point_t p);

void blit_surface_blit(blit_surface_t *dest, blit_surface_t *src, blit_rect_t src_r, blit_point_t dst_p, uint8_t transform);
void blit_surface_stretch_blit(blit_surface_t *dest, blit_surface_t *src, blit_rect_t src_r, blit_rect_t dst_r, uint8_t transform);
void blit_surface_stretch_blit_vspan(blit_surface_t *dest, blit_surface_t *src,
    blit_point_t uv, uint16_t src_height, blit_point_t dp, int16_t dest_height);

void blit_surface_sprite(blit_surface_t *dest, uint16_t index, blit_point_t position, uint8_t transform);
void blit_surface_sprite_scaled(blit_surface_t *dest, uint16_t index, blit_rect_t rect, uint8_t transform);

/**
 * @brief  Save a surface as a 24-bit BMP file.
 * @return True on success.
 */
bool blit_surface_save_bmp(blit_surface_t *s, const char *filename);
void blit_surface_blit_sprite_rect(blit_surface_t *dest, blit_rect_t tile_rect,
    blit_point_t position, uint8_t transform);
blit_rect_t blit_surface_sprite_bounds(blit_surface_t *s, uint16_t index);

static inline uint8_t* blit_surface_ptr(blit_surface_t *s, int32_t x, int32_t y) {
    return s->data + x * s->pixel_stride + y * s->row_stride;
}

static inline uint32_t blit_surface_offset(blit_surface_t *s, int32_t x, int32_t y) {
    return (uint32_t)x + ((uint32_t)y * (uint32_t)s->bounds.w);
}

#endif // BLIT_SURFACE_H
