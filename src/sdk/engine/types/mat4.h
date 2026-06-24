#ifndef BLIT_MAT4_H
#define BLIT_MAT4_H

#include "vec3.h"

typedef struct blit_mat4_t {
    float v00, v01, v02, v03;
    float v10, v11, v12, v13;
    float v20, v21, v22, v23;
    float v30, v31, v32, v33;
} blit_mat4_t;

static inline blit_mat4_t blit_mat4_identity(void) {
    blit_mat4_t m = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    return m;
}

void blit_mat4_mul(blit_mat4_t *lhs, const blit_mat4_t *rhs);

static inline blit_mat4_t blit_mat4_mul_new(blit_mat4_t lhs, const blit_mat4_t rhs) {
    blit_mat4_mul(&lhs, &rhs);
    return lhs;
}

blit_mat4_t blit_mat4_rotation(float a, blit_vec3_t v);
blit_mat4_t blit_mat4_translation(blit_vec3_t v);
blit_mat4_t blit_mat4_scale(blit_vec3_t v);
void blit_mat4_inverse(blit_mat4_t *m);

static inline blit_vec3_t blit_mat4_mul_vec3(const blit_mat4_t *m, blit_vec3_t v) {
    return (blit_vec3_t){
        v.x * m->v00 + v.y * m->v01 + v.z * m->v02 + m->v03,
        v.x * m->v10 + v.y * m->v11 + v.z * m->v12 + m->v13,
        v.x * m->v20 + v.y * m->v21 + v.z * m->v22 + m->v23
    };
}

#endif // BLIT_MAT4_H
