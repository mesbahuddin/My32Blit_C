/**
 * @file    menu.h
 * @brief   Generic menu system for the 32Blit engine.
 */

#ifndef BLIT_MENU_H
#define BLIT_MENU_H

#include <stdint.h>
#include <stdbool.h>
#include "graphics/surface.h"

struct blit_menu_t;

typedef enum {
    BLIT_MENU_ACTION,
    BLIT_MENU_TOGGLE,
    BLIT_MENU_SLIDER,
    BLIT_MENU_SUBMENU
} blit_menu_item_type_t;

typedef struct blit_menu_item_t {
    const char *label;
    blit_menu_item_type_t type;
    void *data;         ///< Pointer to boolean, integer (for slider), or blit_menu_t* (for submenu)
    int value_min;      ///< Minimum value for SLIDER
    int value_max;      ///< Maximum value for SLIDER
    void (*callback)(struct blit_menu_item_t *item);
} blit_menu_item_t;

typedef struct blit_menu_t {
    const char *title;
    blit_menu_item_t *items;
    uint32_t item_count;
    uint32_t selected_index;
    struct blit_menu_t *parent;
} blit_menu_t;

/**
 * @brief Initializes a menu structure.
 */
void blit_menu_init(blit_menu_t *menu, const char *title, blit_menu_item_t *items, uint32_t count);

/**
 * @brief Updates the menu state based on user input.
 * @param menu Pointer to the active menu (may be changed if navigating submenus).
 * @return True if the menu is still active, false if it was closed (e.g., 'Back' on top menu).
 */
bool blit_menu_update(blit_menu_t **active_menu);

/**
 * @brief Renders the menu to a surface.
 */
void blit_menu_render(blit_menu_t *menu, blit_surface_t *fb);

#endif // BLIT_MENU_H
