#ifndef BLIT_MAT3_H
#define BLIT_MAT3_H

#include "vec2.h"

typedef struct blit_mat3_t {
    float v00, v01, v02;
    float v10, v11, v12;
    float v20, v21, v22;
} blit_mat3_t;

static inline blit_mat3_t blit_mat3_identity(void) {
    blit_mat3_t m = {
        1.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f
    };
    return m;
}

void blit_mat3_mul(blit_mat3_t *lhs, const blit_mat3_t *rhs);

static inline blit_mat3_t blit_mat3_mul_new(blit_mat3_t lhs, const blit_mat3_t rhs) {
    blit_mat3_mul(&lhs, &rhs);
    return lhs;
}

blit_mat3_t blit_mat3_rotation(float a);
blit_mat3_t blit_mat3_translation(blit_vec2_t v);
blit_mat3_t blit_mat3_scale(blit_vec2_t v);
void blit_mat3_inverse(blit_mat3_t *m);

#endif // BLIT_MAT3_H
