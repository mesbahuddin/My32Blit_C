/**
 * @file    primitive.c
 * @brief   Software rendering of geometric primitives.
 * @details Implements standard drawing algorithms for:
 *          - Rectangles (Filled)
 *          - Circles (Filled via scanline)
 *          - Lines (Bresenham's algorithm)
 *          - Triangles (Winding-based rasterization)
 *          - Pixels and Spans
 * 
 * @author  Antigravity
 * @date    2026-04-23
 */

#include "primitive.h"
#include "../blit_executable.h"
#include <stdlib.h>

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/**
 * @brief  Clears the surface using the current pen and clip rectangle.
 */
FAST_CODE void blit_surface_clear(blit_surface_t *s) {
    blit_surface_fill_rect(s, s->clip);
}


/**
 * @brief  Draws a filled rectangle.
 * @param  s Target surface.
 * @param  r Rectangle dimensions.
 */
FAST_CODE void blit_surface_fill_rect(blit_surface_t *s, blit_rect_t r) {

    blit_rect_t cr = blit_rect_intersection(&s->clip, &r);
    if (blit_rect_empty(&cr)) return;

    uint32_t o = blit_surface_offset(s, cr.x, cr.y);

    // Optimized full-width clear
    if(cr.x == 0 && cr.w == s->bounds.w) {
        s->pbf(&s->pen, s, o, cr.w * cr.h);
        return;
    }

    // Row-by-row rendering
    for (int32_t y = cr.y; y < cr.y + cr.h; y++) {
        s->pbf(&s->pen, s, o, cr.w);
        o += s->bounds.w;
    }
}

/**
 * @brief  Draws a single pixel.
 */
FAST_CODE void blit_surface_pixel(blit_surface_t *s, blit_point_t p) {
    if (!blit_rect_contains_point(&s->clip, p)) return;
    s->pbf(&s->pen, s, blit_surface_offset(s, p.x, p.y), 1);
}

/**
 * @brief  Draws a vertical line/span.
 */
FAST_CODE void blit_surface_v_span(blit_surface_t *s, blit_point_t p, int16_t c) {
    if (p.x < 0 || p.x >= s->bounds.w) return;
    if (p.y < 0) { c -= -p.y; p.y = 0; }
    if (p.y + c > s->bounds.h) { c -= (p.y + c - s->bounds.h); }

    while (c > 0) {
        s->pbf(&s->pen, s, blit_surface_offset(s, p.x, p.y), 1);
        p.y++;
        c--;
    }
}

/**
 * @brief  Draws a horizontal line/span.
 */
FAST_CODE void blit_surface_h_span(blit_surface_t *s, blit_point_t p, int16_t c) {
    if (p.y < 0 || p.y >= s->bounds.h) return;
    if (p.x < 0) { c -= -p.x; p.x = 0; }
    if (p.x + c > s->bounds.w) { c -= (p.x + c - s->bounds.w); }

    if (c > 0) {
        s->pbf(&s->pen, s, blit_surface_offset(s, p.x, p.y), c);
    }
}

/**
 * @brief  Draws a filled circle using a mid-point scanline algorithm.
 */
void blit_surface_circle(blit_surface_t *s, blit_point_t c, int32_t r) {
    blit_rect_t br = blit_rect_init(c.x - r, c.y - r, r * 2, r * 2);
    if (!blit_rect_intersects(&s->clip, &br)) return;

    int x = r, y = 0, err = -r;
    while (x >= y) {
        int lastY = y;
        err += y; y++; err += y;
        blit_surface_h_span(s, blit_point_init(c.x - x, c.y + lastY), x * 2 + 1);
        if (lastY != 0) {
            blit_surface_h_span(s, blit_point_init(c.x - x, c.y - lastY), x * 2 + 1);
        }
        if (err >= 0) {
            if (x != lastY) {
                blit_surface_h_span(s, blit_point_init(c.x - lastY, c.y + x), lastY * 2 + 1);
                if (x != 0) {
                    blit_surface_h_span(s, blit_point_init(c.x - lastY, c.y - x), lastY * 2 + 1);
                }
                err -= x; x--; err -= x;
            }
        }
    }
}

/**
 * @brief  Draws a line using Bresenham's algorithm.
 */
void blit_surface_line(blit_surface_t *s, blit_point_t p1, blit_point_t p2) {
    int32_t dx = (int32_t)abs(p2.x - p1.x);
    int32_t dy = -(int32_t)abs(p2.y - p1.y);
    int32_t sx = (p1.x < p2.x) ? 1 : -1;
    int32_t sy = (p1.y < p2.y) ? 1 : -1;
    int32_t err = dx + dy;
    blit_point_t p = p1;
    int count = MAX(dx, -dy);
    while (1) {
        if (blit_rect_contains_point(&s->clip, p)) {
            s->pbf(&s->pen, s, blit_surface_offset(s, p.x, p.y), 1);
        }
        if (count-- == 0) break;
        int32_t e2 = err * 2;
        if (e2 >= dy) { err += dy; p.x += sx; }
        if (e2 <= dx) { err += dx; p.y += sy; }
    }
}

/** @brief Internal winding helper for triangle rasterization */
static int32_t orient2d(blit_point_t p1, blit_point_t p2, blit_point_t p3) {
    return (p2.x - p1.x) * (p3.y - p1.y) - (p2.y - p1.y) * (p3.x - p1.x);
}

/** @brief Top-left rule helper for triangle filling */
static bool is_top_left(blit_point_t p1, blit_point_t p2) {
    return (p1.y == p2.y && p1.x > p2.x) || (p1.y < p2.y);
}

/**
 * @brief  Draws a filled triangle using edge-function rasterization.
 * @details Ensures correct coverage using the top-left filling rule.
 */
void blit_surface_triangle(blit_surface_t *s, blit_point_t p1, blit_point_t p2, blit_point_t p3) {
    int32_t minx = MIN(p1.x, MIN(p2.x, p3.x));
    int32_t miny = MIN(p1.y, MIN(p2.y, p3.y));
    int32_t maxx = MAX(p1.x, MAX(p2.x, p3.x));
    int32_t maxy = MAX(p1.y, MAX(p2.y, p3.y));

    blit_rect_t bounds = blit_rect_init(minx, miny, maxx - minx, maxy - miny);
    blit_rect_t mclip = s->clip; mclip.w--; mclip.h--;
    bounds = blit_rect_intersection(&mclip, &bounds);
    if (blit_rect_empty(&bounds)) return;

    int32_t winding = orient2d(p1, p2, p3);
    if (winding < 0) { blit_point_t t = p1; p1 = p3; p3 = t; }

    int8_t bias0 = is_top_left(p2, p3) ? 0 : -1;
    int8_t bias1 = is_top_left(p3, p1) ? 0 : -1;
    int8_t bias2 = is_top_left(p1, p2) ? 0 : -1;

    int32_t a01 = p1.y - p2.y; int32_t b01 = p2.x - p1.x;
    int32_t a12 = p2.y - p3.y; int32_t b12 = p3.x - p2.x;
    int32_t a20 = p3.y - p1.y; int32_t b20 = p1.x - p3.x;

    blit_point_t tl = blit_point_init(bounds.x, bounds.y);
    int32_t w0row = orient2d(p2, p3, tl) + bias0;
    int32_t w1row = orient2d(p3, p1, tl) + bias1;
    int32_t w2row = orient2d(p1, p2, tl) + bias2;

    blit_point_t p;
    for (p.y = bounds.y; p.y <= bounds.y + bounds.h; p.y++) {
        int32_t w0 = w0row; int32_t w1 = w1row; int32_t w2 = w2row;
        for (p.x = bounds.x; p.x <= bounds.x + bounds.w; p.x++) {
            if ((w0 | w1 | w2) >= 0) {
                s->pbf(&s->pen, s, blit_surface_offset(s, p.x, p.y), 1);
            }
            w0 += a12; w1 += a20; w2 += a01;
        }
        w0row += b12; w1row += b20; w2row += b01;
    }
}

/**
 * @brief  Draw a filled polygon using fan triangulation from verts[0].
 */
void blit_surface_polygon(blit_surface_t *s, const blit_point_t *verts, int count) {
    if (count < 3) return;
    for (int i = 1; i < count - 1; i++)
        blit_surface_triangle(s, verts[0], verts[i], verts[i + 1]);
}
