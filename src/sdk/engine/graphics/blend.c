#include "blend.h"
#include <stddef.h>
#include "engine/blit_executable.h"

static inline __attribute__((always_inline)) uint32_t alpha(uint32_t a1, uint32_t a2) {
    return ((a1 + 1) * (a2 + 1)) >> 8;
}

static inline __attribute__((always_inline)) uint32_t alpha3(uint32_t a1, uint32_t a2, uint32_t a3) {
    return ((a1 + 1) * (a2 + 1) * (a3 + 1)) >> 16;
}

static inline __attribute__((always_inline)) uint8_t blend(uint8_t s, uint8_t d, uint8_t a) {
    return d + ((a * (s - d) + 127) >> 8);
}

static inline __attribute__((always_inline)) uint16_t pack_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

static inline __attribute__((always_inline)) void unpack_rgb565(uint16_t rgb565, uint8_t *r, uint8_t *g, uint8_t *b) {
    *r = (rgb565 >> 11) & 0x1F; *r = *r << 3;
    *g = (rgb565 >>  5) & 0x3F; *g = *g << 2;
    *b =  rgb565        & 0x1F; *b = *b << 3;
}

// --- Pen Blending ---

FAST_CODE void blit_blend_rgba_rgba_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt) {
    if(!pen->a) return;
    uint8_t* d = dest->data + (off * 4);
    uint8_t* m = dest->mask ? dest->mask->data + off : NULL;
    uint16_t a1 = alpha(pen->a, dest->alpha);
    do {
        uint16_t a = m ? alpha(a1, *m++) : a1;
        if (a >= 255) {
            *d++ = pen->r; *d++ = pen->g; *d++ = pen->b; *d++ = 255;
        } else if (a > 0) {
            *d = blend(pen->r, *d, a); d++;
            *d = blend(pen->g, *d, a); d++;
            *d = blend(pen->b, *d, a); d++;
            *d = blend(pen->a, *d, a); d++;
        } else { d += 4; }
    } while (--cnt);
}

FAST_CODE void blit_blend_rgba_rgb_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt) {
    if(!pen->a) return;
    uint8_t* d = dest->data + (off * 3);
    uint8_t* m = dest->mask ? dest->mask->data + off : NULL;
    uint16_t a1 = alpha(pen->a, dest->alpha);
    do {
        uint16_t a = m ? alpha(a1, *m++) : a1;
        if (a >= 255) {
            *d++ = pen->r; *d++ = pen->g; *d++ = pen->b;
        } else if (a > 0) {
            *d = blend(pen->r, *d, a); d++;
            *d = blend(pen->g, *d, a); d++;
            *d = blend(pen->b, *d, a); d++;
        } else { d += 3; }
    } while (--cnt);
}

FAST_CODE void blit_blend_rgba_rgb565_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt) {
    if(!pen->a) return;
    uint16_t* d = (uint16_t*)(dest->data + (off * 2));
    uint8_t* m = dest->mask ? dest->mask->data + off : NULL;
    uint16_t a1 = alpha(pen->a, dest->alpha);
    do {
        uint16_t a = m ? alpha(a1, *m++) : a1;
        if (a >= 255) {
            *d++ = pack_rgb565(pen->r, pen->g, pen->b);
        } else if (a > 0) {
            uint8_t r, g, b;
            unpack_rgb565(*d, &r, &g, &b);
            *d++ = pack_rgb565(blend(pen->r, r, a), blend(pen->g, g, a), blend(pen->b, b, a));
        } else { d++; }
    } while (--cnt);
}

FAST_CODE void blit_blend_p_p_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt) {
    uint8_t* d = dest->data + off;
    /* Pen fills are explicit draws: always write the index. Colorkey
     * (transparent_index) applies only to blits (see blit_blend_p_p_blit),
     * never to pen operations — otherwise a fill/clear with palette index 0
     * would be silently skipped because 0 == transparent_index. */
    do {
        *d = pen->a;
        d++;
    } while (--cnt);
}

FAST_CODE void blit_blend_m_m_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt) {
    uint8_t* d = dest->data + off;
    do {
        *d = blend(pen->a, *d, dest->alpha); d++;
    } while (--cnt);
}

// --- Blit Blending ---

FAST_CODE void blit_blend_rgba_rgba_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step) {
    uint8_t* s_ptr = src->palette ? src->data + soff : NULL;
    uint8_t* d = dest->data + (doff * 4);
    uint8_t* m = dest->mask ? dest->mask->data + doff : NULL;
    uint32_t s_off = soff;

    do {
        blit_pen_t pen;
        if (s_ptr) {
            pen = src->palette[*s_ptr];
            s_ptr += src_step;
        } else {
            pen = src->pgf(src, s_off);
            s_off += src_step;
        }

        uint16_t a = src->format == BLIT_FORMAT_RGB ? 255 : pen.a;
        a = m ? alpha3(a, *m++, dest->alpha) : alpha(a, dest->alpha);

        if (a >= 255) {
            *d++ = pen.r; *d++ = pen.g; *d++ = pen.b; *d++ = 255;
        } else if (a > 1) {
            *d = blend(pen.r, *d, a); d++;
            *d = blend(pen.g, *d, a); d++;
            *d = blend(pen.b, *d, a); d++;
            *d = blend(pen.a, *d, a); d++;
        } else { d += 4; }
    } while (--cnt);
}

FAST_CODE void blit_blend_rgba_rgb_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step) {
    uint8_t* s_ptr = src->palette ? src->data + soff : NULL;
    uint8_t* d = dest->data + (doff * 3);
    uint8_t* m = dest->mask ? dest->mask->data + doff : NULL;
    uint32_t s_off = soff;

    do {
        blit_pen_t pen;
        if (s_ptr) {
            pen = src->palette[*s_ptr];
            s_ptr += src_step;
        } else {
            pen = src->pgf(src, s_off);
            s_off += src_step;
        }

        uint16_t a = src->format == BLIT_FORMAT_RGB ? 255 : pen.a;
        a = m ? alpha3(a, *m++, dest->alpha) : alpha(a, dest->alpha);
        if (a >= 255) {
            *d++ = pen.r; *d++ = pen.g; *d++ = pen.b;
        } else if (a > 1) {
            *d = blend(pen.r, *d, a); d++;
            *d = blend(pen.g, *d, a); d++;
            *d = blend(pen.b, *d, a); d++;
        } else { d += 3; }
    } while (--cnt);
}

FAST_CODE void blit_blend_rgba_rgb565_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step) {
    uint8_t* s_ptr = src->palette ? src->data + soff : NULL;
    uint16_t* d = (uint16_t*)(dest->data + (doff * 2));
    uint8_t* m = dest->mask ? dest->mask->data + doff : NULL;
    uint32_t s_off = soff;

    do {
        blit_pen_t pen;
        if (s_ptr) {
            pen = src->palette[*s_ptr];
            s_ptr += src_step;
        } else {
            pen = src->pgf(src, s_off);
            s_off += src_step;
        }

        uint16_t a = src->format == BLIT_FORMAT_RGB ? 255 : pen.a;
        a = m ? alpha3(a, *m++, dest->alpha) : alpha(a, dest->alpha);
        if (a >= 255) {
            *d++ = pack_rgb565(pen.r, pen.g, pen.b);
        } else if (a > 1) {
            uint8_t r, g, b;
            unpack_rgb565(*d, &r, &g, &b);
            *d++ = pack_rgb565(blend(pen.r, r, a), blend(pen.g, g, a), blend(pen.b, b, a));
        } else { d++; }
    } while (--cnt);
}

FAST_CODE void blit_blend_p_p_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step) {
    uint8_t *s = src->data + soff;
    uint8_t *d = dest->data + doff;
    uint8_t transparent = src->transparent_index;
    do {
        if (src->palette ? src->palette[*s].a != 0 : *s != transparent) { *d = *s; }
        d++; s += src_step;
    } while (--cnt);
}

FAST_CODE void blit_blend_m_m_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step) {
    uint8_t *s = src->data + soff;
    uint8_t *d = dest->data + doff;
    do {
        *d = blend(*s, *d, dest->alpha); d++;
        s += src_step;
    } while (--cnt);
}

// --- Pen Getters ---

FAST_CODE blit_pen_t blit_get_pen_rgba(const blit_surface_t *surf, uint32_t off) {
    uint8_t *ptr = surf->data + (off * 4);
    return blit_pen_init(ptr[0], ptr[1], ptr[2], ptr[3]);
}

FAST_CODE blit_pen_t blit_get_pen_rgb(const blit_surface_t *surf, uint32_t off) {
    uint8_t *ptr = surf->data + (off * 3);
    // Swapped B and R to match Hardware JPEG BGR output
    return blit_pen_init(ptr[2], ptr[1], ptr[0], 255);
}

FAST_CODE blit_pen_t blit_get_pen_rgb565(const blit_surface_t *surf, uint32_t off) {
    uint16_t rgb565 = *(uint16_t *)(surf->data + (off * 2));
    uint8_t r, g, b;
    unpack_rgb565(rgb565, &r, &g, &b);
    return blit_pen_init(r, g, b, 255);
}

FAST_CODE blit_pen_t blit_get_pen_p(const blit_surface_t *surf, uint32_t off) {
    uint8_t idx = surf->data[off];
    return surf->palette[idx];
}

blit_pen_t blit_get_pen_m(const blit_surface_t *surf, uint32_t off) {
    uint8_t alpha = surf->data[off];
    return blit_pen_init(255, 255, 255, alpha);
}

// --- Custom blend setters ---

void blit_surface_set_pen_blend(blit_surface_t *s, blit_pen_blend_func_t f) { s->pbf = f; }
void blit_surface_set_blit_blend(blit_surface_t *s, blit_blit_blend_func_t f) { s->bbf = f; }
void blit_surface_set_pen_get(blit_surface_t *s, blit_pen_get_func_t f) { s->pgf = f; }
