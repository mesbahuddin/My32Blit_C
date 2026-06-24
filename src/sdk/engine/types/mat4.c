#include "mat4.h"
#include "../math/constants.h"

void blit_mat4_mul(blit_mat4_t *lhs, const blit_mat4_t *m) {
    float r00 = lhs->v00 * m->v00 + lhs->v01 * m->v10 + lhs->v02 * m->v20 + lhs->v03 * m->v30;
    float r01 = lhs->v00 * m->v01 + lhs->v01 * m->v11 + lhs->v02 * m->v21 + lhs->v03 * m->v31;
    float r02 = lhs->v00 * m->v02 + lhs->v01 * m->v12 + lhs->v02 * m->v22 + lhs->v03 * m->v32;
    float r03 = lhs->v00 * m->v03 + lhs->v01 * m->v13 + lhs->v02 * m->v23 + lhs->v03 * m->v33;
    float r10 = lhs->v10 * m->v00 + lhs->v11 * m->v10 + lhs->v12 * m->v20 + lhs->v13 * m->v30;
    float r11 = lhs->v10 * m->v01 + lhs->v11 * m->v11 + lhs->v12 * m->v21 + lhs->v13 * m->v31;
    float r12 = lhs->v10 * m->v02 + lhs->v11 * m->v12 + lhs->v12 * m->v22 + lhs->v13 * m->v32;
    float r13 = lhs->v10 * m->v03 + lhs->v11 * m->v13 + lhs->v12 * m->v23 + lhs->v13 * m->v33;
    float r20 = lhs->v20 * m->v00 + lhs->v21 * m->v10 + lhs->v22 * m->v20 + lhs->v23 * m->v30;
    float r21 = lhs->v20 * m->v01 + lhs->v21 * m->v11 + lhs->v22 * m->v21 + lhs->v23 * m->v31;
    float r22 = lhs->v20 * m->v02 + lhs->v21 * m->v12 + lhs->v22 * m->v22 + lhs->v23 * m->v32;
    float r23 = lhs->v20 * m->v03 + lhs->v21 * m->v13 + lhs->v22 * m->v23 + lhs->v23 * m->v33;
    float r30 = lhs->v30 * m->v00 + lhs->v31 * m->v10 + lhs->v32 * m->v20 + lhs->v33 * m->v30;
    float r31 = lhs->v30 * m->v01 + lhs->v31 * m->v11 + lhs->v32 * m->v21 + lhs->v33 * m->v31;
    float r32 = lhs->v30 * m->v02 + lhs->v31 * m->v12 + lhs->v32 * m->v22 + lhs->v33 * m->v32;
    float r33 = lhs->v30 * m->v03 + lhs->v31 * m->v13 + lhs->v32 * m->v23 + lhs->v33 * m->v33;

    lhs->v00 = r00; lhs->v01 = r01; lhs->v02 = r02; lhs->v03 = r03;
    lhs->v10 = r10; lhs->v11 = r11; lhs->v12 = r12; lhs->v13 = r13;
    lhs->v20 = r20; lhs->v21 = r21; lhs->v22 = r22; lhs->v23 = r23;
    lhs->v30 = r30; lhs->v31 = r31; lhs->v32 = r32; lhs->v33 = r33;
}

blit_mat4_t blit_mat4_rotation(float a, blit_vec3_t v) {
    blit_vec3_normalize(&v);

    a *= (BLIT_PI / 180.0f);

    float c = cosf(a);
    float s = sinf(a);
    float t = 1.0f - c;

    blit_mat4_t r = blit_mat4_identity();

    r.v00 = v.x * v.x * t + c;
    r.v01 = v.x * v.y * t - v.z * s;
    r.v02 = v.x * v.z * t + v.y * s;
    r.v10 = v.y * v.x * t + v.z * s;
    r.v11 = v.y * v.y * t + c;
    r.v12 = v.y * v.z * t - v.x * s;
    r.v20 = v.z * v.x * t - v.y * s;
    r.v21 = v.z * v.y * t + v.x * s;
    r.v22 = v.z * v.z * t + c;

    return r;
}

blit_mat4_t blit_mat4_translation(blit_vec3_t v) {
    blit_mat4_t r = blit_mat4_identity();
    r.v03 = v.x; r.v13 = v.y; r.v23 = v.z;
    return r;
}

blit_mat4_t blit_mat4_scale(blit_vec3_t v) {
    blit_mat4_t r = blit_mat4_identity();
    r.v00 = v.x; r.v11 = v.y; r.v22 = v.z;
    return r;
}

void blit_mat4_inverse(blit_mat4_t *m) {
    blit_mat4_t copy = *m;

    float s0 = copy.v00 * copy.v11 - copy.v10 * copy.v01;
    float s1 = copy.v00 * copy.v12 - copy.v10 * copy.v02;
    float s2 = copy.v00 * copy.v13 - copy.v10 * copy.v03;
    float s3 = copy.v01 * copy.v12 - copy.v11 * copy.v02;
    float s4 = copy.v01 * copy.v13 - copy.v11 * copy.v03;
    float s5 = copy.v02 * copy.v13 - copy.v12 * copy.v03;
    float c5 = copy.v22 * copy.v33 - copy.v32 * copy.v23;
    float c4 = copy.v21 * copy.v33 - copy.v31 * copy.v23;
    float c3 = copy.v21 * copy.v32 - copy.v31 * copy.v22;
    float c2 = copy.v20 * copy.v33 - copy.v30 * copy.v23;
    float c1 = copy.v20 * copy.v32 - copy.v30 * copy.v22;
    float c0 = copy.v20 * copy.v31 - copy.v30 * copy.v21;

    float invdet = 1.0f / (s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0);

    m->v00 = (copy.v11 * c5 - copy.v12 * c4 + copy.v13 * c3) * invdet;
    m->v01 = (-copy.v01 * c5 + copy.v02 * c4 - copy.v03 * c3) * invdet;
    m->v02 = (copy.v31 * s5 - copy.v32 * s4 + copy.v33 * s3) * invdet;
    m->v03 = (-copy.v21 * s5 + copy.v22 * s4 - copy.v23 * s3) * invdet;
    m->v10 = (-copy.v10 * c5 + copy.v12 * c2 - copy.v13 * c1) * invdet;
    m->v11 = (copy.v00 * c5 - copy.v02 * c2 + copy.v03 * c1) * invdet;
    m->v12 = (-copy.v30 * s5 + copy.v32 * s2 - copy.v33 * s1) * invdet;
    m->v13 = (copy.v20 * s5 - copy.v22 * s2 + copy.v23 * s1) * invdet;
    m->v20 = (copy.v10 * c4 - copy.v11 * c2 + copy.v13 * c0) * invdet;
    m->v21 = (-copy.v00 * c4 + copy.v01 * c2 - copy.v03 * c0) * invdet;
    m->v22 = (copy.v30 * s4 - copy.v31 * s2 + copy.v33 * s0) * invdet;
    m->v23 = (-copy.v20 * s4 + copy.v21 * s2 - copy.v23 * s0) * invdet;
    m->v30 = (-copy.v10 * c3 + copy.v11 * c1 - copy.v12 * c0) * invdet;
    m->v31 = (copy.v00 * c3 - copy.v01 * c1 + copy.v02 * c0) * invdet;
    m->v32 = (-copy.v30 * s3 + copy.v31 * s1 - copy.v32 * s0) * invdet;
    m->v33 = (copy.v20 * s3 - copy.v21 * s1 + copy.v22 * s0) * invdet;
}
