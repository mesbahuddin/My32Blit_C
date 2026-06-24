#include <stdio.h>
#include "engine/types/vec2.h"
#include "engine/types/mat3.h"
#include "engine/math/interpolation.h"

void test_math() {
    printf("\n--- Starting Math Tests ---\n");

    // Vec2 Tests
    blit_vec2_t v1 = blit_vec2_init(1.0f, 2.0f);
    blit_vec2_t v2 = blit_vec2_init(3.0f, 4.0f);
    blit_vec2_add(&v1, &v2);
    if (v1.x == 4.0f && v1.y == 6.0f) {
        printf("[PASS] Vec2 Add\n");
    } else {
        printf("[FAIL] Vec2 Add: expected (4,6), got (%f,%f)\n", v1.x, v1.y);
    }

    float dot = blit_vec2_dot(&v1, &v2);
    if (dot == (4.0f * 3.0f + 6.0f * 4.0f)) {
        printf("[PASS] Vec2 Dot\n");
    } else {
        printf("[FAIL] Vec2 Dot: expected 36, got %f\n", dot);
    }

    // Mat3 Tests
    blit_mat3_t m = blit_mat3_identity();
    blit_vec2_t p = blit_vec2_init(1.0f, 1.0f);
    blit_vec2_transform(&p, &m);
    if (p.x == 1.0f && p.y == 1.0f) {
        printf("[PASS] Mat3 Identity Transform\n");
    } else {
        printf("[FAIL] Mat3 Identity Transform\n");
    }

    m = blit_mat3_translation(blit_vec2_init(10.0f, 20.0f));
    blit_vec2_transform(&p, &m);
    if (p.x == 11.0f && p.y == 21.0f) {
        printf("[PASS] Mat3 Translation\n");
    } else {
        printf("[FAIL] Mat3 Translation: expected (11,21), got (%f,%f)\n", p.x, p.y);
    }

    // Interpolation Tests
    float l = blit_lerp(0.5f, 0.0f, 10.0f);
    if (l == 5.0f) {
         printf("[PASS] Lerp\n");
    } else {
         printf("[FAIL] Lerp: expected 5, got %f\n", l);
    }

    printf("--- Math Tests Complete ---\n\n");
}
