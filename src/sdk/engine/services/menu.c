#include "menu.h"
#include "input.h"
#include "graphics/font.h"
#include "graphics/text.h"
#include <string.h>
#include <stdio.h>

void blit_menu_init(blit_menu_t *menu, const char *title, blit_menu_item_t *items, uint32_t count) {
    /**
     * Initializes a menu structure with a title and a list of items.
     * The selected_index is reset to the first item (0).
     */
    menu->title = title;
    menu->items = items;
    menu->item_count = count;
    menu->selected_index = 0;
    menu->parent = NULL;
}

bool blit_menu_update(blit_menu_t **active_menu) {
    blit_menu_t *menu = *active_menu;
    if (!menu) return false;

    // --- Navigation (Up/Down) ---
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_UP)) {
        if (menu->selected_index > 0) menu->selected_index--;
        else menu->selected_index = menu->item_count - 1; // Wrap to bottom
    }
    
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_DOWN)) {
        if (menu->selected_index < menu->item_count - 1) menu->selected_index++;
        else menu->selected_index = 0; // Wrap to top
    }

    blit_menu_item_t *selected = &menu->items[menu->selected_index];

    // --- Selection (A) ---
    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        if (selected->type == BLIT_MENU_SUBMENU) {
            // Push submenu and link back to parent for 'Back' navigation
            blit_menu_t *submenu = (blit_menu_t *)selected->data;
            submenu->parent = menu;
            *active_menu = submenu;
        } else if (selected->type == BLIT_MENU_TOGGLE) {
            bool *val = (bool *)selected->data;
            *val = !(*val);
            if (selected->callback) selected->callback(selected);
        } else if (selected->type == BLIT_MENU_ACTION) {
            if (selected->callback) selected->callback(selected);
        }
    }

    // --- Back / Exit (B) ---
    if (blit_buttons_pressed(BLIT_BUTTON_B)) {
        if (menu->parent) {
            *active_menu = menu->parent; // Go up one level
        } else {
            return false; // Exit the entire menu system
        }
    }

    // --- Value Adjustment (Left/Right for Sliders) ---
    if (selected->type == BLIT_MENU_SLIDER) {
        int *val = (int *)selected->data;
        if (blit_buttons_pressed(BLIT_BUTTON_DPAD_LEFT)) {
            if (*val > selected->value_min) (*val)--;
            if (selected->callback) selected->callback(selected);
        }
        if (blit_buttons_pressed(BLIT_BUTTON_DPAD_RIGHT)) {
            if (*val < selected->value_max) (*val)++;
            if (selected->callback) selected->callback(selected);
        }
    }

    return true;
}

void blit_menu_render(blit_menu_t *menu, blit_surface_t *fb) {
    if (!menu || !fb) return;

    // Draw background overlay
    fb->pen = blit_pen_init(0, 0, 0, 200);
    blit_surface_clear(fb);

    blit_point_t p = blit_point_init(fb->bounds.w / 2, 20);
    
    // Title
    fb->pen = blit_pen_init(255, 255, 100, 255);
    blit_surface_text(fb, menu->title, &blit_minimal_font, p, true, BLIT_ALIGN_CENTER_H);
    p.y += 20;

    // Items
    for (uint32_t i = 0; i < menu->item_count; i++) {
        blit_menu_item_t *item = &menu->items[i];
        
        if (i == menu->selected_index) {
            fb->pen = blit_pen_init(255, 255, 255, 255);
            // Draw selection cursor
            blit_point_t cursor_p = blit_point_init(p.x - 60, p.y);
            blit_surface_text(fb, ">", &blit_minimal_font, cursor_p, true, BLIT_ALIGN_LEFT);
        } else {
            fb->pen = blit_pen_init(150, 150, 150, 255);
        }

        // Label
        blit_surface_text(fb, item->label, &blit_minimal_font, p, true, BLIT_ALIGN_CENTER_H);

        // Value display
        char val_buf[32] = "";
        if (item->type == BLIT_MENU_TOGGLE) {
            bool val = *(bool *)item->data;
            sprintf(val_buf, "[%s]", val ? "ON" : "OFF");
        } else if (item->type == BLIT_MENU_SLIDER) {
            int val = *(int *)item->data;
            sprintf(val_buf, "< %d >", val);
        } else if (item->type == BLIT_MENU_SUBMENU) {
            strcpy(val_buf, "...");
        }

        if (val_buf[0] != '\0') {
            blit_point_t val_p = blit_point_init(p.x + 80, p.y);
            blit_surface_text(fb, val_buf, &blit_minimal_font, val_p, true, BLIT_ALIGN_RIGHT);
        }

        p.y += 12;
    }

    // Footer
    fb->pen = blit_pen_init(100, 100, 100, 255);
    blit_point_t footer_p = blit_point_init(fb->bounds.w / 2, fb->bounds.h - 15);
    blit_surface_text(fb, "A:Select  B:Back", &blit_minimal_font, footer_p, true, BLIT_ALIGN_CENTER_H);
}
