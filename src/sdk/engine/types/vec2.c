#include "vec2.h"
#include "mat3.h"

float blit_vec2_length(const blit_vec2_t *v) {
    return sqrtf(v->x * v->x + v->y * v->y);
}

void blit_vec2_normalize(blit_vec2_t *v) {
    float d = blit_vec2_length(v);
    if (d > 0.0f) {
        v->x /= d;
        v->y /= d;
    }
}

float blit_vec2_cross(const blit_vec2_t *v1, const blit_vec2_t *v2) {
    return v1->x * v2->y - v1->y * v2->x;
}

float blit_vec2_dot(const blit_vec2_t *v1, const blit_vec2_t *v2) {
    return (v1->x * v2->x) + (v1->y * v2->y);
}

void blit_vec2_rotate(blit_vec2_t *v, float a) {
    float c = cosf(a);
    float s = sinf(a);
    float rx = v->x * c - v->y * s;
    float ry = v->x * s + v->y * c;
    v->x = rx;
    v->y = ry;
}

void blit_vec2_transform(blit_vec2_t *v, const blit_mat3_t *m) {
    float tx = v->x;
    float ty = v->y;
    v->x = (m->v00 * tx + m->v01 * ty + m->v02);
    v->y = (m->v10 * tx + m->v11 * ty + m->v12);
}

float blit_vec2_angle(const blit_vec2_t *v1, const blit_vec2_t *v2) {
    return atan2f(v1->x * v2->y - v1->y * v2->x, v1->x * v2->x + v1->y * v2->y);
}

float blit_vec2_angle_to(const blit_vec2_t *v1, const blit_vec2_t *v2) {
    return atan2f(v1->y - v2->y, v1->x - v2->x);
}
