#include "interpolation.h"

float blit_lerp_range(float value, float start, float end, float min, float max) {
    value = value < start ? start : (value > end ? end : value);
    return ((value / (end - start)) * (max - min)) + min;
}

float blit_lerp(float value, float start, float end) {
    return (value - start) / (end - start);
}

blit_vec2_t blit_lerp_vec2_range(float value, float start, float end, blit_vec2_t min, blit_vec2_t max) {
    value = value < start ? start : (value > end ? end : value);
    blit_vec2_t diff = blit_vec2_sub_new(max, min);
    blit_vec2_mul_scalar(&diff, value / (end - start));
    return blit_vec2_add_new(diff, min);
}

blit_vec2_t blit_lerp_vec2(float value, blit_vec2_t start, blit_vec2_t end) {
    blit_vec2_t diff = blit_vec2_sub_new(end, start);
    blit_vec2_mul_scalar(&diff, value);
    return blit_vec2_add_new(diff, start);
}
