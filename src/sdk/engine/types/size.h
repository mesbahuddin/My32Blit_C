#ifndef BLIT_SIZE_H
#define BLIT_SIZE_H

#include <stdint.h>
#include <stdbool.h>
#include "point.h"

typedef struct blit_size_t {
    int32_t w;
    int32_t h;
} blit_size_t;

static inline blit_size_t blit_size_init(int32_t w, int32_t h) {
    blit_size_t s = {w, h};
    return s;
}

static inline bool blit_size_empty(const blit_size_t *s) {
    return s->w <= 0 || s->h <= 0;
}

static inline int32_t blit_size_area(const blit_size_t *s) {
    return s->w * s->h;
}

static inline bool blit_size_contains(const blit_size_t *s, blit_point_t p) {
    return p.x >= 0 && p.y >= 0 && p.x < s->w && p.y < s->h;
}

static inline bool blit_size_eq(blit_size_t lhs, blit_size_t rhs) {
    return lhs.w == rhs.w && lhs.h == rhs.h;
}

#endif // BLIT_SIZE_H
