/**
 * @file    mode7.h
 * @brief   Emulate mode7 perspective graphics effects.
 */

#ifndef BLIT_MODE7_H
#define BLIT_MODE7_H

#include "engine/graphics/surface.h"
#include "engine/graphics/tilemap.h"
#include "engine/types/vec2.h"
#include "engine/types/rect.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Draw a mode7 perspective floor.
 * @param  dest     Destination surface
 * @param  tm       Tilemap to draw as the floor
 * @param  fov      Camera field of view (in radians)
 * @param  angle    Camera rotation angle (in radians)
 * @param  pos      Camera position in world space
 * @param  near_z   Distance to nearest visible point
 * @param  far_z    Distance to furthest visible point
 * @param  viewport Screen viewport to render into
 */
void blit_mode7_draw(blit_surface_t *dest, blit_tilemap_t *tm, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport);

/**
 * @brief Convert world coordinates to screen coordinates.
 */
blit_vec2_t blit_mode7_world_to_screen(blit_vec2_t w, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport);

/**
 * @brief Convert screen coordinates to mode7 world-space coordinates.
 */
blit_vec2_t blit_mode7_screen_to_world(blit_vec2_t s, float fov, float angle, blit_vec2_t pos, float near_z, float far_z, blit_rect_t viewport);

/**
 * @brief Calculate sprite scale factor from world distance. scale = near_z / distance.
 */
float blit_mode7_world_to_scale(float near_z, const blit_vec2_t *pos, const blit_vec2_t *world_pos);

#ifdef __cplusplus
}
#endif

#endif // BLIT_MODE7_H
