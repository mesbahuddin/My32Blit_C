#ifndef BLIT_PEN_H
#define BLIT_PEN_H

#include <stdint.h>
#include <stdbool.h>

typedef struct blit_pen_t {
    uint8_t r, g, b, a;
} blit_pen_t;

static inline blit_pen_t blit_pen_init(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    blit_pen_t p = {r, g, b, a};
    return p;
}

static inline bool blit_pen_eq(blit_pen_t p1, blit_pen_t p2) {
    return p1.r == p2.r && p1.g == p2.g && p1.b == p2.b && p1.a == p2.a;
}

#endif // BLIT_PEN_H
