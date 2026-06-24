#ifndef BLIT_TEXT_H
#define BLIT_TEXT_H

#include "surface.h"
#include "font.h"

void blit_surface_text(blit_surface_t *s, const char *message, const blit_font_t *font, blit_point_t p, bool variable, blit_text_align_t align);
void blit_surface_text_rect(blit_surface_t *s, const char *message, const blit_font_t *font, blit_rect_t r, bool variable, blit_text_align_t align);
blit_size_t blit_measure_text(const char *message, const blit_font_t *font, bool variable);
uint32_t blit_wrap_text(char *message, uint32_t width, const blit_font_t *font, bool variable);

#endif // BLIT_TEXT_H
