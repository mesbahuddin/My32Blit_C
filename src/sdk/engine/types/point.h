#ifndef BLIT_POINT_H
#define BLIT_POINT_H

#include <stdint.h>
#include <stdbool.h>
#include "vec2.h"

typedef struct blit_point_t {
    int32_t x;
    int32_t y;
} blit_point_t;

struct blit_mat3_t;

static inline blit_point_t blit_point_init(int32_t x, int32_t y) {
    blit_point_t p = {x, y};
    return p;
}

static inline blit_point_t blit_point_from_vec2(blit_vec2_t v) {
    return blit_point_init((int32_t)v.x, (int32_t)v.y);
}

static inline blit_vec2_t blit_point_to_vec2(blit_point_t p) {
    return blit_vec2_init((float)p.x, (float)p.y);
}

static inline void blit_point_sub(blit_point_t *lhs, const blit_point_t *rhs) {
    lhs->x -= rhs->x;
    lhs->y -= rhs->y;
}

static inline void blit_point_add(blit_point_t *lhs, const blit_point_t *rhs) {
    lhs->x += rhs->x;
    lhs->y += rhs->y;
}

static inline void blit_point_mul_scalar(blit_point_t *lhs, float a) {
    lhs->x = (int32_t)(lhs->x * a);
    lhs->y = (int32_t)(lhs->y * a);
}

static inline void blit_point_div_scalar(blit_point_t *lhs, int32_t a) {
    lhs->x /= a;
    lhs->y /= a;
}

void blit_point_transform(blit_point_t *p, const struct blit_mat3_t *m);

static inline bool blit_point_eq(blit_point_t lhs, blit_point_t rhs) {
    return lhs.x == rhs.x && lhs.y == rhs.y;
}

#endif // BLIT_POINT_H
