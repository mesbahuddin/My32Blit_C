#ifndef BLIT_MENU_SYSTEM_H
#define BLIT_MENU_SYSTEM_H

#include <stdbool.h>
#include "graphics/surface.h"

void blit_menu_system_init(void);
float blit_menu_backlight_limit(void);
void blit_menu_system_toggle(void);
bool blit_menu_system_is_active(void);
void blit_menu_system_update(void);
void blit_menu_system_render(blit_surface_t *fb);

#endif // BLIT_MENU_SYSTEM_H
