#ifndef BLIT_INTERPOLATION_H
#define BLIT_INTERPOLATION_H

#include "../types/vec2.h"

float blit_lerp(float value, float start, float end);
float blit_lerp_range(float value, float start, float end, float min, float max);
blit_vec2_t blit_lerp_vec2(float value, blit_vec2_t start, blit_vec2_t end);
blit_vec2_t blit_lerp_vec2_range(float value, float start, float end, blit_vec2_t min, blit_vec2_t max);

#endif // BLIT_INTERPOLATION_H
