#ifndef BLIT_RECT_H
#define BLIT_RECT_H

#include "point.h"
#include "size.h"

typedef struct blit_rect_t {
    int32_t x, y, w, h;
} blit_rect_t;

static inline blit_rect_t blit_rect_init(int32_t x, int32_t y, int32_t w, int32_t h) {
    blit_rect_t r = {x, y, w, h};
    return r;
}

static inline blit_rect_t blit_rect_from_points(blit_point_t tl, blit_point_t br) {
    return blit_rect_init(tl.x, tl.y, br.x - tl.x, br.y - tl.y);
}

static inline blit_rect_t blit_rect_from_point_size(blit_point_t tl, blit_size_t s) {
    return blit_rect_init(tl.x, tl.y, s.w, s.h);
}

static inline blit_size_t blit_rect_size(const blit_rect_t *r) {
    return blit_size_init(r->w, r->h);
}

static inline bool blit_rect_empty(const blit_rect_t *r) {
    return r->w <= 0 || r->h <= 0;
}

static inline bool blit_rect_contains_point(const blit_rect_t *r, blit_point_t p) {
    return p.x >= r->x && p.y >= r->y && p.x < r->x + r->w && p.y < r->y + r->h;
}

static inline bool blit_rect_contains_rect(const blit_rect_t *r, const blit_rect_t *p) {
    return p->x >= r->x && p->y >= r->y && p->x + p->w <= r->x + r->w && p->y + p->h <= r->y + r->h;
}

static inline bool blit_rect_intersects(const blit_rect_t *r1, const blit_rect_t *r2) {
    return !(r1->x > r2->x + r2->w || r1->x + r1->w < r2->x || r1->y > r2->y + r2->h || r1->y + r1->h < r2->y);
}

blit_rect_t blit_rect_intersection(const blit_rect_t *r1, const blit_rect_t *r2);

static inline void blit_rect_deflate(blit_rect_t *r, int32_t v) {
    r->x += v;
    r->y += v;
    r->w -= 2 * v;
    r->h -= 2 * v;
}

static inline void blit_rect_inflate(blit_rect_t *r, int32_t v) {
    r->x -= v;
    r->y -= v;
    r->w += 2 * v;
    r->h += 2 * v;
}

static inline blit_point_t blit_rect_clamp(const blit_rect_t *r, blit_point_t p) {
    return blit_point_init(
        p.x < r->x ? r->x : (p.x > r->x + r->w ? r->x + r->w : p.x),
        p.y < r->y ? r->y : (p.y > r->y + r->h ? r->y + r->h : p.y)
    );
}

static inline blit_point_t blit_rect_tl(const blit_rect_t *r) { return blit_point_init(r->x, r->y); }
static inline blit_point_t blit_rect_tr(const blit_rect_t *r) { return blit_point_init(r->x + r->w, r->y); }
static inline blit_point_t blit_rect_bl(const blit_rect_t *r) { return blit_point_init(r->x, r->y + r->h); }
static inline blit_point_t blit_rect_br(const blit_rect_t *r) { return blit_point_init(r->x + r->w, r->y + r->h); }
static inline blit_point_t blit_rect_center(const blit_rect_t *r) { return blit_point_init(r->x + r->w / 2, r->y + r->h / 2); }

#endif // BLIT_RECT_H
