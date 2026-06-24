#include "geometry.h"
#include <float.h>

bool blit_ray_sphere_intersect(blit_vec3_t ray_origin, blit_vec3_t ray_vector, blit_vec3_t sphere_origin, float sphere_radius, blit_vec3_t *point, float *distance, blit_vec3_t *normal) {
    blit_vec3_t l = blit_vec3_sub_new(sphere_origin, ray_origin);
    float tca = blit_vec3_dot(&l, &ray_vector);
    float d2 = blit_vec3_dot(&l, &l) - tca * tca;

    if (d2 > (sphere_radius * sphere_radius)) {
        return false;
    }

    float thc = sqrtf(sphere_radius * sphere_radius - d2);
    float t0 = tca - thc;
    float t1 = tca + thc;

    if (t0 < 0) {
        t0 = t1;
    }

    if (t0 < 0) {
        return false;
    }

    if (point) {
        *point = blit_vec3_mul_scalar_new(ray_vector, t0);
        blit_vec3_add(point, &ray_origin);

        if (distance) {
            *distance = t0;
        }

        if (normal) {
            *normal = blit_vec3_sub_new(*point, sphere_origin);
            blit_vec3_normalize(normal);
        }
    }

    return true;
}

bool blit_ray_circle_intersect(blit_vec2_t ray_origin, blit_vec2_t ray_vector, blit_vec2_t circle_origin, float circle_radius, blit_vec2_t *point, float *distance, blit_vec2_t *normal) {
    blit_vec2_t l = blit_vec2_sub_new(ray_origin, circle_origin);

    float a = blit_vec2_length(&ray_vector) * blit_vec2_length(&ray_vector);
    float b = 2.0f * blit_vec2_dot(&ray_vector, &l);
    float c = blit_vec2_length(&l) * blit_vec2_length(&l) - circle_radius * circle_radius;

    float q = b * b - 4.0f * a * c;

    if (q < 0.0f) {
        return false;
    }

    float g = 1.0f / (2.0f * a);
    q = g * sqrtf(q);
    b = (-b * g);

    if (b < 0.0f) {
        return false;
    }

    if (point) {
        *point = blit_vec2_mul_scalar_new(ray_vector, b - q);
        blit_vec2_add(point, &ray_origin);

        if (distance) {
            *distance = (b - q);
        }

        if (normal) {
            *normal = blit_vec2_sub_new(*point, circle_origin);
            blit_vec2_normalize(normal);
        }
    }

    return true;
}

bool blit_ray_line_intersect(blit_vec2_t ray_origin, blit_vec2_t ray_vector, blit_vec2_t start, blit_vec2_t end, blit_vec2_t *point, float *distance) {
    blit_vec2_t v1 = blit_vec2_sub_new(ray_origin, start);
    blit_vec2_t v2 = blit_vec2_sub_new(end, start);
    blit_vec2_t v3 = blit_vec2_init(-ray_vector.y, ray_vector.x);
    float d = blit_vec2_dot(&v2, &v3);

    if (fabsf(d) < FLT_EPSILON) {
        return false;
    }

    float t1 = blit_vec2_cross(&v2, &v1) / d;
    float t2 = blit_vec2_dot(&v1, &v2) / d;

    if (t1 >= 0.0f && t2 >= 0.0f && t2 <= 1.0f) {
        if (point) {
            *point = blit_vec2_mul_scalar_new(v2, t1);
            blit_vec2_add(point, &start);

            if (distance) {
                blit_vec2_t diff = blit_vec2_sub_new(*point, ray_origin);
                *distance = blit_vec2_length(&diff);
            }
        }
        return true;
    }

    return false;
}
