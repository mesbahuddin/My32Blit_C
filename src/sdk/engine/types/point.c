#include "point.h"
#include "mat3.h"

void blit_point_transform(blit_point_t *p, const blit_mat3_t *m) {
    float tx = (float)p->x;
    float ty = (float)p->y;
    p->x = (int32_t)(m->v00 * tx + m->v01 * ty + m->v02);
    p->y = (int32_t)(m->v10 * tx + m->v11 * ty + m->v12);
}
