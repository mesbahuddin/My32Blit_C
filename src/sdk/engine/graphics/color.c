#include "color.h"

blit_pen_t blit_hsv_to_rgba(float h, float s, float v) {
    int i = (int)(h * 6);
    float f = h * 6 - i;

    v = v * 255.0f;

    float sv = s * v;
    float fsv = f * sv;

    uint8_t p = (uint8_t)(-sv + v);
    uint8_t q = (uint8_t)(-fsv + v);
    uint8_t t = (uint8_t)(fsv - sv + v);
    uint8_t bv = (uint8_t)v;

    switch (i % 6) {
        default:
        case 0: return blit_pen_init(bv, t, p, 255);
        case 1: return blit_pen_init(q, bv, p, 255);
        case 2: return blit_pen_init(p, bv, t, 255);
        case 3: return blit_pen_init(p, q, bv, 255);
        case 4: return blit_pen_init(t, p, bv, 255);
        case 5: return blit_pen_init(bv, p, q, 255);
    }
}
