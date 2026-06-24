/**
 * @file    mode7.c
 * @brief   Emulate mode7 perspective graphics effects.
 */
#include "mode7.h"
#include "engine/types/mat3.h"
#include "engine/math/interpolation.h"
#include <math.h>

/**
 * @brief  Calculates a 2D world coordinate corresponding to a specific screen pixel.
 *         This function applies perspective projection math used in pseudo-3D engines.
 * 
 * @param  s        The 2D coordinate on the screen.
 * @param  fov      Camera field of view in radians.
 * @param  angle    Camera Z-axis rotation angle in radians.
 * @param  pos      Camera position in the 2D world.
 * @param  near_z   Distance from the camera to the near clipping plane.
 * @param  far_z    Distance from the camera to the far clipping plane.
 * @param  viewport The rectangular bounds of the screen/camera viewport.
 * @return blit_vec2_t The calculated 2D world coordinate that maps to the given screen coordinate.
 */
blit_vec2_t blit_mode7_screen_to_world(blit_vec2_t s, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport) {
    // 1. Calculate the 'forward' vector for the camera based on rotation angle
    blit_vec2_t forward = blit_vec2_init(0, -1);
    blit_mat3_t rot_forward = blit_mat3_rotation(angle);
    blit_vec2_transform(&forward, &rot_forward);

    blit_vec2_t left = forward;
    blit_mat3_t rot_left = blit_mat3_rotation(-(fov / 2.0f));
    blit_vec2_transform(&left, &rot_left);

    blit_vec2_t right = forward;
    blit_mat3_t rot_right = blit_mat3_rotation(fov / 2.0f);
    blit_vec2_transform(&right, &rot_right);

    // 4. Calculate the distance on the Z-plane for this specific horizontal scanline (s.y)
    //    Lines closer to the bottom of the viewport are near (near_z).
    //    Lines near the top (horizon) are far (far_z).
    float distance = ((far_z - near_z) / (float)(s.y - viewport.y)) + near_z;

    // 5. Calculate the absolute world coordinates for the far left edge and far right edge of this specific scanline
    blit_vec2_t swc = blit_vec2_add_new(pos, blit_vec2_mul_scalar_new(left, distance));
    blit_vec2_t ewc = blit_vec2_add_new(pos, blit_vec2_mul_scalar_new(right, distance));

    // 6. Linearly interpolate between the left and right world coordinates to find the exact point for the specific X screen pixel
    return blit_lerp_vec2_range(s.x, viewport.x, viewport.x + viewport.w, swc, ewc);
}

/**
 * @brief  Projects a 2D world coordinate onto the 2D screen viewport.
 *         Useful for tracking sprites or objects that exist in the Mode 7 world onto the screen.
 * 
 * @param  w        The 2D coordinate in the world.
 * @param  fov      Camera field of view in radians.
 * @param  angle    Camera Z-axis rotation angle in radians.
 * @param  pos      Camera position in the 2D world.
 * @param  near_z   Distance from the camera to the near clipping plane.
 * @param  far_z    Distance from the camera to the far clipping plane.
 * @param  viewport The rectangular bounds of the screen/camera viewport.
 * @return blit_vec2_t The projected screen coordinate.
 */
blit_vec2_t blit_mode7_world_to_screen(blit_vec2_t w, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport) {
    float hfov = fov / 2.0f;

    // Vector pointing from camera to the target world point
    blit_vec2_t v = blit_vec2_sub_new(w, pos);
    blit_vec2_normalize(&v);

    blit_vec2_t f = blit_vec2_init(0, -1);
    blit_mat3_t rot_f = blit_mat3_rotation(angle);
    blit_vec2_transform(&f, &rot_f);

    blit_vec2_t wd_vec = blit_vec2_sub_new(w, pos);
    float wd = blit_vec2_length(&wd_vec);
    
    float dot = blit_vec2_dot(&f, &v);
    float det = f.x * v.y - f.y * v.x;
    float theta = atan2f(det, dot);
    float costheta = cosf(theta);
    float ctd = wd * costheta;

    float pd = ctd / cosf(hfov);

    float theta_sign = theta >= 0.0f ? 1.0f : -1.0f;

    float hsl = sqrtf((pd * pd) - (ctd * ctd));
    float so = hsl + (sqrtf((wd * wd) - (ctd * ctd)) * theta_sign);
    float r = so / (hsl * 2.0f);

    blit_vec2_t s = blit_vec2_init(
        r * viewport.w,
        ((far_z - near_z) / (pd - near_z)) + viewport.y
    );

    return s;
}

float blit_mode7_world_to_scale(float near_z, const blit_vec2_t *pos, const blit_vec2_t *world_pos) {
    blit_vec2_t d = blit_vec2_sub_new(*world_pos, *pos);
    float dist = blit_vec2_length(&d);
    return (dist > 0.001f) ? (near_z / dist) : 1.0f;
}

/**
 * @brief  Renders an entire tilemap with a pseudo-3D perspective projection.
 *         This iterates over every horizontal scanline on the screen and maps it to a trapezoidal slice in the 2D tilemap.
 * 
 * @param  dest     Destination surface to draw to.
 * @param  tm       Tilemap structure representing the 'floor'.
 * @param  fov      Camera field of view in radians.
 * @param  angle    Camera rotation angle.
 * @param  pos      Camera position in the 2D world.
 * @param  near_z   Camera near clipping plane distance.
 * @param  far_z    Camera far clipping plane distance.
 * @param  viewport The screen area to render the mode 7 floor into.
 */
void blit_mode7_draw(blit_surface_t *dest, blit_tilemap_t *tm, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport) {
    // Intersect the requested viewport with the destination clip area to avoid out-of-bounds drawing
    blit_rect_t view = blit_rect_intersection(&dest->clip, &viewport);

    // Render scanlines bottom up, up to the horizon (view.y)
    for (int y = view.y; y < view.y + view.h; y++) {
        // Calculate the world coordinates for the far left edge of this screen scanline
        blit_vec2_t swc = blit_mode7_screen_to_world(blit_vec2_init(viewport.x, y), fov, angle, pos, near_z, far_z, viewport);
        
        // Calculate the world coordinates for the far right edge of this screen scanline
        blit_vec2_t ewc = blit_mode7_screen_to_world(blit_vec2_init(viewport.x + viewport.w, y), fov, angle, pos, near_z, far_z, viewport);

        // Utilize the high-performance tilemap texture span renderer to draw the distorted horizontal line
        blit_tilemap_texture_span(tm, dest, blit_point_init(viewport.x, y), viewport.w, swc, ewc);
    }
}
