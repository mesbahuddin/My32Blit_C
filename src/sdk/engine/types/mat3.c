#include "mat3.h"

void blit_mat3_mul(blit_mat3_t *lhs, const blit_mat3_t *m) {
    float r00 = lhs->v00 * m->v00 + lhs->v01 * m->v10 + lhs->v02 * m->v20;
    float r01 = lhs->v00 * m->v01 + lhs->v01 * m->v11 + lhs->v02 * m->v21;
    float r02 = lhs->v00 * m->v02 + lhs->v01 * m->v12 + lhs->v02 * m->v22;
    float r10 = lhs->v10 * m->v00 + lhs->v11 * m->v10 + lhs->v12 * m->v20;
    float r11 = lhs->v10 * m->v01 + lhs->v11 * m->v11 + lhs->v12 * m->v21;
    float r12 = lhs->v10 * m->v02 + lhs->v11 * m->v12 + lhs->v12 * m->v22;
    float r20 = lhs->v20 * m->v00 + lhs->v21 * m->v10 + lhs->v22 * m->v20;
    float r21 = lhs->v20 * m->v01 + lhs->v21 * m->v11 + lhs->v22 * m->v21;
    float r22 = lhs->v20 * m->v02 + lhs->v21 * m->v12 + lhs->v22 * m->v22;

    lhs->v00 = r00; lhs->v01 = r01; lhs->v02 = r02;
    lhs->v10 = r10; lhs->v11 = r11; lhs->v12 = r12;
    lhs->v20 = r20; lhs->v21 = r21; lhs->v22 = r22;
}

blit_mat3_t blit_mat3_rotation(float a) {
    float c = cosf(a);
    float s = sinf(a);

    blit_mat3_t r = blit_mat3_identity();
    r.v00 = c;
    r.v01 = -s;
    r.v10 = s;
    r.v11 = c;

    return r;
}

blit_mat3_t blit_mat3_translation(blit_vec2_t v) {
    blit_mat3_t r = blit_mat3_identity();
    r.v02 = v.x;
    r.v12 = v.y;
    return r;
}

blit_mat3_t blit_mat3_scale(blit_vec2_t v) {
    blit_mat3_t r = blit_mat3_identity();
    r.v00 = v.x;
    r.v11 = v.y;
    return r;
}

void blit_mat3_inverse(blit_mat3_t *m) {
    blit_mat3_t copy = *m;

    float invdet = 1.0f /
      ( copy.v00 * (copy.v11 * copy.v22 - copy.v21 * copy.v12) -
        copy.v01 * (copy.v10 * copy.v22 - copy.v12 * copy.v20) +
        copy.v02 * (copy.v10 * copy.v21 - copy.v11 * copy.v20) );

    m->v00 = (copy.v11 * copy.v22 - copy.v21 * copy.v12) * invdet;
    m->v01 = (copy.v02 * copy.v21 - copy.v01 * copy.v22) * invdet;
    m->v02 = (copy.v01 * copy.v12 - copy.v02 * copy.v11) * invdet;
    m->v10 = (copy.v12 * copy.v20 - copy.v10 * copy.v22) * invdet;
    m->v11 = (copy.v00 * copy.v22 - copy.v02 * copy.v20) * invdet;
    m->v12 = (copy.v10 * copy.v02 - copy.v00 * copy.v12) * invdet;
    m->v20 = (copy.v10 * copy.v21 - copy.v20 * copy.v11) * invdet;
    m->v21 = (copy.v20 * copy.v01 - copy.v00 * copy.v21) * invdet;
    m->v22 = (copy.v00 * copy.v11 - copy.v10 * copy.v01) * invdet;
}
