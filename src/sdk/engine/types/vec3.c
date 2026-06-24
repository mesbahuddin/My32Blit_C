#include "vec3.h"
#include "mat4.h"

void blit_vec3_normalize(blit_vec3_t *v) {
    float d = blit_vec3_length(v);
    if (d > 0.0f) {
        v->x /= d;
        v->y /= d;
        v->z /= d;
    }
}

float blit_vec3_length(const blit_vec3_t *v) {
    return sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
}

blit_vec3_t blit_vec3_cross(const blit_vec3_t *v1, const blit_vec3_t *v2) {
    return blit_vec3_init(
        v1->y * v2->z - v1->z * v2->y,
        v1->z * v2->x - v1->x * v2->z,
        v1->x * v2->y - v1->y * v2->x
    );
}

float blit_vec3_dot(const blit_vec3_t *v1, const blit_vec3_t *v2) {
    return (v1->x * v2->x) + (v1->y * v2->y) + (v1->z * v2->z);
}

void blit_vec3_transform(blit_vec3_t *v, const blit_mat4_t *m) {
    float w = m->v30 * v->x + m->v31 * v->y + m->v32 * v->z + m->v33;
    float tx = v->x;
    float ty = v->y;
    float tz = v->z;
    v->x = (m->v00 * tx + m->v01 * ty + m->v02 * tz + m->v03) / w;
    v->y = (m->v10 * tx + m->v11 * ty + m->v12 * tz + m->v13) / w;
    v->z = (m->v20 * tx + m->v21 * ty + m->v22 * tz + m->v23) / w;
}
