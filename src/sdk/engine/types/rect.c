#include "rect.h"

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

blit_rect_t blit_rect_intersection(const blit_rect_t *r1, const blit_rect_t *r2) {
    int32_t x1 = MAX(r1->x, r2->x);
    int32_t y1 = MAX(r1->y, r2->y);
    int32_t x2 = MIN(r1->x + r1->w, r2->x + r2->w);
    int32_t y2 = MIN(r1->y + r1->h, r2->y + r2->h);
    
    if (x2 <= x1 || y2 <= y1) {
        return blit_rect_init(0, 0, 0, 0);
    }
    return blit_rect_init(x1, y1, x2 - x1, y2 - y1);
}
