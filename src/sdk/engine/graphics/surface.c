/**
 * @file    surface.c
 * @brief   Core graphics surface and blitting implementation.
 * @details This file provides the foundation for the 2D software renderer.
 *          It handles surface initialization, format-specific blending 
 *          binding, and high-performance blitting/stretching routines 
 *          with support for transparency and coordinate transforms.
 * 
 * @author  Antigravity
 * @date    2026-04-23
 */

#include "surface.h"
#include "blend.h"
#include "engine/blit_executable.h"
#include "engine/graphics/decode/image.h"
#include "engine/graphics/decode/sprite.h"
#include <stdlib.h>
#ifndef BLIT_APP_BUILD
#include "ff.h"
#endif
#include <string.h>

/**
 * @brief  Initialize a graphics surface.
 * @param  s       Pointer to the surface structure to initialize.
 * @param  data    Pointer to the pixel buffer.
 * @param  format  Pixel format (RGB, RGBA, P, etc.).
 * @param  bounds  Width and height of the buffer.
 * @note   This function binds the appropriate blending and pixel-access 
 *         functions based on the requested format.
 */
void blit_surface_init(blit_surface_t *s, uint8_t *data, blit_pixel_format_t format, blit_size_t bounds) {
    s->data = data;
    s->owned_data = NULL;
    s->bounds = bounds;
    s->format = format;
    s->clip = blit_rect_init(0, 0, bounds.w, bounds.h);
    s->alpha = 255;
    s->pen = blit_pen_init(255, 255, 255, 255);
    s->mask = NULL;
    s->palette = NULL;
    s->sprites = NULL;
    s->transparent_index = 0;
    s->sprite_size = 8; // Default to 8x8

    s->pixel_stride = blit_pixel_format_stride[(uint8_t)format];
    s->row_stride = s->pixel_stride * bounds.w;

    // Bind format-specific function pointers for blitting and pen operations
    switch (format) {
        case BLIT_FORMAT_RGBA:
            s->pbf = blit_blend_rgba_rgba_pen;
            s->bbf = blit_blend_rgba_rgba_blit;
            s->pgf = blit_get_pen_rgba;
            break;
        case BLIT_FORMAT_RGB:
            s->pbf = blit_blend_rgba_rgb_pen;
            s->bbf = blit_blend_rgba_rgb_blit;
            s->pgf = blit_get_pen_rgb;
            break;
        case BLIT_FORMAT_P:
            s->pbf = blit_blend_p_p_pen;
            s->bbf = blit_blend_p_p_blit;
            s->pgf = blit_get_pen_p;
            break;
        case BLIT_FORMAT_M:
            s->pbf = blit_blend_m_m_pen;
            s->bbf = blit_blend_m_m_blit;
            s->pgf = blit_get_pen_m;
            break;
        case BLIT_FORMAT_RGB565:
            s->pbf = blit_blend_rgba_rgb565_pen;
            s->bbf = blit_blend_rgba_rgb565_blit;
            s->pgf = blit_get_pen_rgb565;
            break;
        default:
            s->pbf = NULL;
            s->bbf = NULL;
            s->pgf = NULL;
            break;
    }
}

/**
 * @brief  Loads a surface from a packed binary asset (SPRITE format).
 */
void blit_surface_load(blit_surface_t *s, const uint8_t *data) {
    size_t length = data ? ((uint32_t)data[8] | ((uint32_t)data[9] << 8) |
        ((uint32_t)data[10] << 16) | ((uint32_t)data[11] << 24)) : 0;
    (void)blit_surface_load_sized(s, data, length);
}

bool blit_surface_load_sized(blit_surface_t *s, const uint8_t *data, size_t length) {
    if (!s) return false;
    memset(s, 0, sizeof(*s));
    blit_sprite_view_t v;
    if (!blit_sprite_parse(data, length, &v) || !blit_sprite_decode(&v, NULL, 0)) return false;
    uint8_t *pixels = (uint8_t *)v.pixels;
    if (v.encoding) {
        pixels = malloc(v.pixel_count);
        if (!pixels) return false;
        if (!blit_sprite_decode(&v, pixels, v.pixel_count)) { free(pixels); return false; }
    }
    blit_surface_init(s, pixels, BLIT_FORMAT_P, blit_size_init(v.width, v.height));
    s->palette = (blit_pen_t *)v.palette;
    if (v.encoding) s->owned_data = pixels;
    return true;
}

void blit_surface_unload(blit_surface_t *s) {
    if (!s) return;
    free(s->owned_data);
    memset(s, 0, sizeof(*s));
}

/**
 * @brief  Returns the pixel coordinates of a sprite in a sprite sheet.
 * @param  s     Sprite sheet surface.
 * @param  index Sprite index.
 * @return blit_rect_t representing the source bounds.
 */
blit_rect_t blit_surface_sprite_bounds(blit_surface_t *s, uint16_t index) {
    uint8_t ss = s->sprite_size ? s->sprite_size : 8;
    uint16_t cols = s->bounds.w / ss;
    return blit_rect_init((index % cols) * ss, (index / cols) * ss, ss, ss);
}

/**
 * @brief  Draws a sprite from the surface's attached sprite sheet.
 * @param  dest     Destination surface.
 * @param  index    Sprite index.
 * @param  position Destination coordinates.
 * @param  transform Flip/Rotation transform.
 */
void blit_surface_sprite(blit_surface_t *dest, uint16_t index, blit_point_t position, uint8_t transform) {
    if(dest->sprites == NULL) return;
    blit_surface_blit(
        dest,
        dest->sprites,
        blit_surface_sprite_bounds(dest->sprites, index),
        position,
        transform);
}

/**
 * @brief  Copy a rectangular region from one surface to another.
 * @param  dest      Target surface.
 * @param  src       Source surface.
 * @param  src_r     Source rectangle.
 * @param  dst_p     Target top-left coordinate.
 * @param  transform Optional flip/rotation.
 * @details Implements 1:1 blitting with clipping.
 */
FAST_CODE void blit_surface_blit(blit_surface_t *dest, blit_surface_t *src, blit_rect_t src_r, blit_point_t dst_p, uint8_t transform) {
    blit_rect_t dst_rect = blit_rect_init(dst_p.x, dst_p.y, src_r.w, src_r.h);
    blit_rect_t dr = blit_rect_intersection(&dest->clip, &dst_rect);
    if (blit_rect_empty(&dr)) return;

    int left = dr.x - dst_p.x;
    int top = dr.y - dst_p.y;
    int right = src_r.w - (src_r.w - dr.w) + left - 1;
    int bottom = src_r.h - (src_r.h - dr.h) + top - 1;

    if (transform & BLIT_TRANSFORM_VERTICAL) {
        top = src_r.h - 1 - top;
        bottom = src_r.h - 1 - bottom;
    }
    if (transform & BLIT_TRANSFORM_HORIZONTAL) {
        left = src_r.w - 1 - left;
        right = src_r.w - 1 - right;
    }

    int y_step = top < bottom ? 1 : -1;
    int x_step = left < right ? 1 : -1;

    if (transform & BLIT_TRANSFORM_XYSWAP)
        x_step *= src->bounds.w;

    uint32_t dest_offset = blit_surface_offset(dest, dr.x, dr.y);
    uint32_t src_offset;

    int y_count = dr.h;
    int y = top;
    do {
        if (transform & BLIT_TRANSFORM_XYSWAP)
            src_offset = blit_surface_offset(src, src_r.x + y, src_r.y + left);
        else
            src_offset = blit_surface_offset(src, src_r.x + left, src_r.y + y);

        dest->bbf(src, src_offset, dest, dest_offset, dr.w, x_step);

        dest_offset += dest->bounds.w;
        y += y_step;
    } while (--y_count);
}

/**
 * @brief  Stretches a source region to fit a destination rectangle.
 * @param  dest      Target surface.
 * @param  src       Source surface.
 * @param  src_r     Source rectangle.
 * @param  dst_r     Destination rectangle.
 * @param  transform Optional flip/rotation.
 * @details Implements scaling blitting with clipping.
 */
FAST_CODE void blit_surface_stretch_blit(blit_surface_t *dest, blit_surface_t *src, blit_rect_t src_r, blit_rect_t dst_r, uint8_t transform) {
    blit_rect_t cdr = blit_rect_intersection(&dest->clip, &dst_r);
    if (blit_rect_empty(&cdr)) return;

    static const int fix_shift = 16;

    int scale_x = (src_r.w << fix_shift) / dst_r.w;
    int scale_y = (src_r.h << fix_shift) / dst_r.h;

    int left = (cdr.x - dst_r.x) * scale_x;
    int top = (cdr.y - dst_r.y) * scale_y;

    int y_step = scale_y;
    int x_step = scale_x;

    if (transform & BLIT_TRANSFORM_VERTICAL) {
        top = (src_r.h << fix_shift) - 1 - top;
        y_step = -y_step;
    }

    if (transform & BLIT_TRANSFORM_HORIZONTAL) {
        left = (src_r.w << fix_shift) - 1 - left;
        x_step = -x_step;
    }

    uint32_t dest_offset = blit_surface_offset(dest, cdr.x, cdr.y);
    uint32_t src_offset;

    int y_count = cdr.h;
    int y = top;

    int x_scale_px = dst_r.w > src_r.w ? (int)((1 << fix_shift) / scale_x) : 1;
    if (x_scale_px > cdr.w) x_scale_px = cdr.w;

    do {
        int x_count = cdr.w;
        int x = left;

        int src_step = 1;

        if (transform & BLIT_TRANSFORM_XYSWAP) {
            src_offset = blit_surface_offset(src, src_r.x + (y >> fix_shift), src_r.y);
            src_step = src->bounds.w;
        } else {
            src_offset = blit_surface_offset(src, src_r.x, src_r.y + (y >> fix_shift));
        }

        int num = (x & ((1 << fix_shift) - 1)) == 0 ? x_scale_px : 1;
        do {
            int new_x = x + x_step * num;

            if ((x >> fix_shift) == (new_x >> fix_shift) && x_count > num) {
                num++;
                new_x += x_step;
            }

            blit_pen_t pen = src->pgf(src, src_offset + (x >> fix_shift) * src_step);
            dest->pbf(&pen, dest, dest_offset, num);
            dest_offset += num;

            x = new_x;
            x_count -= num;
            num = x_count < x_scale_px ? x_count : x_scale_px;
            if (num <= 0) num = 1;
        } while (x_count > 0);

        dest_offset += dest->bounds.w - cdr.w;
        y += y_step;
    } while (--y_count);
}

FAST_CODE void blit_surface_stretch_blit_vspan(blit_surface_t *dest, blit_surface_t *src,
    blit_point_t uv, uint16_t src_height, blit_point_t dp, int16_t dest_height) {

    if (dest_height <= 0) return;

    int32_t clip_y = dest->clip.y > dp.y ? dest->clip.y : dp.y;
    int32_t clip_h = (dest->clip.y + dest->clip.h < dp.y + dest_height ? dest->clip.y + dest->clip.h : dp.y + dest_height) - clip_y;

    if (clip_h <= 0) return;

    static const int fix_shift = 16;
    int scale_v = ((int)src_height << fix_shift) / dest_height;
    int top = (clip_y - dp.y) * scale_v;

    uint32_t dest_offset = blit_surface_offset(dest, dp.x, clip_y);

    int y_count = clip_h;
    int v = top;

    // Fast-path: Paletted source (BLIT_FORMAT_P) to RGB565 destination (BLIT_FORMAT_RGB565) without mask
    if (src->format == BLIT_FORMAT_P && dest->format == BLIT_FORMAT_RGB565 && !dest->mask) {
        uint16_t *d_buf = (uint16_t *)dest->data;
        uint8_t *s_buf = (uint8_t *)src->data;
        uint16_t d_width = dest->bounds.w;
        uint8_t d_alpha = dest->alpha;

        do {
            uint32_t src_offset = uv.x + (uv.y + (v >> fix_shift)) * src->bounds.w;
            uint8_t idx = s_buf[src_offset];
            blit_pen_t pen = src->palette[idx];

            if (pen.a > 0) {
                uint32_t blended_a = (pen.a * (d_alpha + 1)) >> 8;
                uint16_t *d_pixel = d_buf + dest_offset;
                if (blended_a >= 255) {
                    *d_pixel = ((pen.r >> 3) << 11) | ((pen.g >> 2) << 5) | (pen.b >> 3);
                } else {
                    uint16_t bg = *d_pixel;
                    uint8_t br = (bg >> 11) & 0x1F; br = (br << 3) | (br >> 2);
                    uint8_t bg_g = (bg >> 5) & 0x3F; bg_g = (bg_g << 2) | (bg_g >> 4);
                    uint8_t bb = bg & 0x1F; bb = (bb << 3) | (bb >> 2);

                    uint8_t r = br + ((blended_a * (pen.r - br) + 127) >> 8);
                    uint8_t g = bg_g + ((blended_a * (pen.g - bg_g) + 127) >> 8);
                    uint8_t b = bb + ((blended_a * (pen.b - bb) + 127) >> 8);

                    *d_pixel = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
                }
            }
            dest_offset += d_width;
            v += scale_v;
        } while (--y_count);
        return;
    }

    // Fallback standard path
    do {
        uint32_t src_offset = blit_surface_offset(src, uv.x, uv.y + (v >> fix_shift));
        blit_pen_t pen = src->pgf(src, src_offset);
        dest->pbf(&pen, dest, dest_offset, 1);

        dest_offset += dest->bounds.w;
        v += scale_v;
    } while (--y_count);
}

void blit_surface_blit_sprite_rect(blit_surface_t *dest, blit_rect_t tile_rect,
    blit_point_t position, uint8_t transform) {

    if (!dest->sprites) return;

    uint8_t ss = dest->sprites->sprite_size ? dest->sprites->sprite_size : 8;
    blit_rect_t pixel_rect = blit_rect_init(
        tile_rect.x * ss, tile_rect.y * ss,
        tile_rect.w * ss, tile_rect.h * ss);

    blit_surface_blit(dest, dest->sprites, pixel_rect, position, transform);
}

void blit_surface_sprite_scaled(blit_surface_t *dest, uint16_t index, blit_rect_t rect, uint8_t transform) {
    if (!dest->sprites) return;
    blit_rect_t src_r = blit_surface_sprite_bounds(dest->sprites, index);
    blit_surface_stretch_blit(dest, dest->sprites, src_r, rect, transform);
}

#ifndef BLIT_APP_BUILD
bool blit_surface_save_bmp(blit_surface_t *s, const char *filename) {
    FIL f;
    if (f_open(&f, filename, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK)
        return false;

    int w = s->bounds.w;
    int h = s->bounds.h;
    uint32_t row_size = (w * 3 + 3) & ~3;
    uint32_t data_size = row_size * h;
    uint32_t file_size = 14 + 40 + data_size;

    uint8_t hdr[14] = {'B','M', 0,0,0,0, 0,0, 0,0, 54,0,0,0};
    uint8_t info[40] = {40,0,0,0, 0,0,0,0, 0,0,0,0, 1,0, 24,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0};
    memcpy(hdr+2, &file_size, 4); memcpy(info+4, &w, 4); memcpy(info+8, &h, 4);
    UINT bw; f_write(&f, hdr, 14, &bw); f_write(&f, info, 40, &bw);

    for (int y = h-1; y >= 0; y--) {
        uint8_t row[320*3+3] = {0};
        for (int x = 0; x < w; x++) {
            uint16_t p = ((uint16_t *)s->data)[y * w + x];
            row[x*3+0] = (p & 0x1F) << 3;
            row[x*3+1] = ((p>>5) & 0x3F) << 2;
            row[x*3+2] = ((p>>11) & 0x1F) << 3;
        }
        f_write(&f, row, row_size, &bw);
    }
    f_close(&f);
    return true;
}
#endif // BLIT_APP_BUILD
