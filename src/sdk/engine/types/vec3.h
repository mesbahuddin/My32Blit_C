#ifndef BLIT_VEC3_H
#define BLIT_VEC3_H

#include <math.h>

typedef struct blit_vec3_t {
    float x;
    float y;
    float z;
} blit_vec3_t;

struct blit_mat4_t;

static inline blit_vec3_t blit_vec3_init(float x, float y, float z) {
    blit_vec3_t v = {x, y, z};
    return v;
}

static inline void blit_vec3_sub(blit_vec3_t *lhs, const blit_vec3_t *rhs) {
    lhs->x -= rhs->x;
    lhs->y -= rhs->y;
    lhs->z -= rhs->z;
}

static inline void blit_vec3_add(blit_vec3_t *lhs, const blit_vec3_t *rhs) {
    lhs->x += rhs->x;
    lhs->y += rhs->y;
    lhs->z += rhs->z;
}

static inline void blit_vec3_mul_scalar(blit_vec3_t *lhs, float a) {
    lhs->x *= a;
    lhs->y *= a;
    lhs->z *= a;
}

static inline void blit_vec3_mul_vec(blit_vec3_t *lhs, const blit_vec3_t *rhs) {
    lhs->x *= rhs->x;
    lhs->y *= rhs->y;
    lhs->z *= rhs->z;
}

static inline void blit_vec3_div_scalar(blit_vec3_t *lhs, float a) {
    lhs->x /= a;
    lhs->y /= a;
    lhs->z /= a;
}

static inline void blit_vec3_div_vec(blit_vec3_t *lhs, const blit_vec3_t *rhs) {
    lhs->x /= rhs->x;
    lhs->y /= rhs->y;
    lhs->z /= rhs->z;
}

static inline blit_vec3_t blit_vec3_sub_new(blit_vec3_t lhs, const blit_vec3_t rhs) {
    blit_vec3_sub(&lhs, &rhs);
    return lhs;
}

static inline blit_vec3_t blit_vec3_add_new(blit_vec3_t lhs, const blit_vec3_t rhs) {
    blit_vec3_add(&lhs, &rhs);
    return lhs;
}

static inline blit_vec3_t blit_vec3_mul_scalar_new(blit_vec3_t lhs, float a) {
    blit_vec3_mul_scalar(&lhs, a);
    return lhs;
}

static inline blit_vec3_t blit_vec3_neg(blit_vec3_t v) {
    return blit_vec3_init(-v.x, -v.y, -v.z);
}

void  blit_vec3_normalize(blit_vec3_t *v);
float blit_vec3_length(const blit_vec3_t *v);
blit_vec3_t blit_vec3_cross(const blit_vec3_t *v1, const blit_vec3_t *v2);
float blit_vec3_dot(const blit_vec3_t *v1, const blit_vec3_t *v2);
void  blit_vec3_transform(blit_vec3_t *v, const struct blit_mat4_t *m);

#endif // BLIT_VEC3_H
