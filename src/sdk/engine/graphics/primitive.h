#ifndef BLIT_PRIMITIVE_H
#define BLIT_PRIMITIVE_H

#include "surface.h"

void blit_surface_line(blit_surface_t *s, blit_point_t p1, blit_point_t p2);
void blit_surface_fill_rect(blit_surface_t *s, blit_rect_t r);
void blit_surface_circle(blit_surface_t *s, blit_point_t c, int32_t r);
void blit_surface_triangle(blit_surface_t *s, blit_point_t p1, blit_point_t p2, blit_point_t p3);
void blit_surface_h_span(blit_surface_t *s, blit_point_t p, int16_t c);
void blit_surface_v_span(blit_surface_t *s, blit_point_t p, int16_t c);

/**
 * @brief  Draw a filled polygon using fan triangulation.
 * @param  s     Destination surface
 * @param  verts Array of vertices
 * @param  count Number of vertices (≥3)
 */
void blit_surface_polygon(blit_surface_t *s, const blit_point_t *verts, int count);

#endif // BLIT_PRIMITIVE_H
