#ifndef BLIT_VEC2_H
#define BLIT_VEC2_H

#include <math.h>

typedef struct blit_vec2_t {
    float x;
    float y;
} blit_vec2_t;

struct blit_mat3_t;

static inline blit_vec2_t blit_vec2_init(float x, float y) {
    blit_vec2_t v = {x, y};
    return v;
}

static inline void blit_vec2_sub(blit_vec2_t *lhs, const blit_vec2_t *rhs) {
    lhs->x -= rhs->x;
    lhs->y -= rhs->y;
}

static inline void blit_vec2_add(blit_vec2_t *lhs, const blit_vec2_t *rhs) {
    lhs->x += rhs->x;
    lhs->y += rhs->y;
}

static inline void blit_vec2_mul_scalar(blit_vec2_t *lhs, float a) {
    lhs->x *= a;
    lhs->y *= a;
}

static inline void blit_vec2_mul_vec(blit_vec2_t *lhs, const blit_vec2_t *rhs) {
    lhs->x *= rhs->x;
    lhs->y *= rhs->y;
}

static inline void blit_vec2_div_scalar(blit_vec2_t *lhs, float a) {
    lhs->x /= a;
    lhs->y /= a;
}

static inline void blit_vec2_div_vec(blit_vec2_t *lhs, const blit_vec2_t *rhs) {
    lhs->x /= rhs->x;
    lhs->y /= rhs->y;
}

static inline blit_vec2_t blit_vec2_sub_new(blit_vec2_t lhs, const blit_vec2_t rhs) {
    blit_vec2_sub(&lhs, &rhs);
    return lhs;
}

static inline blit_vec2_t blit_vec2_add_new(blit_vec2_t lhs, const blit_vec2_t rhs) {
    blit_vec2_add(&lhs, &rhs);
    return lhs;
}

static inline blit_vec2_t blit_vec2_mul_scalar_new(blit_vec2_t lhs, float a) {
    blit_vec2_mul_scalar(&lhs, a);
    return lhs;
}

static inline blit_vec2_t blit_vec2_neg(blit_vec2_t v) {
    return blit_vec2_init(-v.x, -v.y);
}

float blit_vec2_length(const blit_vec2_t *v);
void  blit_vec2_normalize(blit_vec2_t *v);
float blit_vec2_cross(const blit_vec2_t *v1, const blit_vec2_t *v2);
float blit_vec2_dot(const blit_vec2_t *v1, const blit_vec2_t *v2);
void  blit_vec2_rotate(blit_vec2_t *v, float a);
void  blit_vec2_transform(blit_vec2_t *v, const struct blit_mat3_t *m);
float blit_vec2_angle(const blit_vec2_t *v1, const blit_vec2_t *v2);
float blit_vec2_angle_to(const blit_vec2_t *v1, const blit_vec2_t *v2);

#endif // BLIT_VEC2_H
