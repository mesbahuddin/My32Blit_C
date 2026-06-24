#ifndef BLIT_GEOMETRY_H
#define BLIT_GEOMETRY_H

#include <stdbool.h>
#include "../types/vec2.h"
#include "../types/vec3.h"

bool blit_ray_sphere_intersect(blit_vec3_t ray_origin, blit_vec3_t ray_vector, blit_vec3_t sphere_origin, float sphere_radius, blit_vec3_t *point, float *distance, blit_vec3_t *normal);
bool blit_ray_circle_intersect(blit_vec2_t ray_origin, blit_vec2_t ray_vector, blit_vec2_t circle_origin, float circle_radius, blit_vec2_t *point, float *distance, blit_vec2_t *normal);
bool blit_ray_line_intersect(blit_vec2_t ray_origin, blit_vec2_t ray_vector, blit_vec2_t start, blit_vec2_t end, blit_vec2_t *point, float *distance);

#endif // BLIT_GEOMETRY_H
