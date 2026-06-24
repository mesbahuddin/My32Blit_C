#ifndef BLIT_BLEND_H
#define BLIT_BLEND_H

#include "surface.h"

// Pen blending functions
void blit_blend_rgba_rgba_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);
void blit_blend_rgba_rgb_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);
void blit_blend_rgba_rgb565_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);
void blit_blend_p_p_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);
void blit_blend_m_m_pen(const blit_pen_t *pen, const blit_surface_t *dest, uint32_t off, uint32_t cnt);

// Blit blending functions
void blit_blend_rgba_rgba_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);
void blit_blend_rgba_rgb_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);
void blit_blend_rgba_rgb565_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);
void blit_blend_p_p_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);
void blit_blend_m_m_blit(const blit_surface_t *src, uint32_t soff, const blit_surface_t *dest, uint32_t doff, uint32_t cnt, int32_t src_step);

// Custom blend setters
void blit_surface_set_pen_blend(blit_surface_t *s, blit_pen_blend_func_t f);
void blit_surface_set_blit_blend(blit_surface_t *s, blit_blit_blend_func_t f);
void blit_surface_set_pen_get(blit_surface_t *s, blit_pen_get_func_t f);

// Pen getters
blit_pen_t blit_get_pen_rgba(const blit_surface_t *surf, uint32_t off);
blit_pen_t blit_get_pen_rgb(const blit_surface_t *surf, uint32_t off);
blit_pen_t blit_get_pen_rgb565(const blit_surface_t *surf, uint32_t off);
blit_pen_t blit_get_pen_p(const blit_surface_t *surf, uint32_t off);
blit_pen_t blit_get_pen_m(const blit_surface_t *surf, uint32_t off);

#endif // BLIT_BLEND_H
