/**
 * @file    test_ui.c
 * @brief   Testing suite for Phase 18: System Features (Profiler & Menus).
 */

#include "engine/app.h"
#include "engine/engine.h"
#include "engine/graphics/surface.h"
#include "engine/graphics/text.h"
#include "engine/graphics/font.h"
#include "engine/input.h"
#include "engine/profiler.h"
#include "engine/menu.h"
#include "engine/graphics/primitive.h"
#include <stdio.h>

/* --- Menu State --- */
static bool show_profiler = true;
static bool invert_display = false;
static int brightness = 100;
static bool menu_active = false;

static void on_toggle_profiler(blit_menu_item_t *item) {
    (void)item;
    // Logic is handled by the shared 'show_profiler' bool
}

static blit_menu_item_t main_menu_items[] = {
    { "Show Profiler", BLIT_MENU_TOGGLE, &show_profiler, 0, 0, on_toggle_profiler },
    { "Brightness",    BLIT_MENU_SLIDER, &brightness,    0, 100, NULL },
    { "Invert Color",  BLIT_MENU_TOGGLE, &invert_display, 0, 0, NULL },
    { "Exit Menu",     BLIT_MENU_ACTION, NULL,           0, 0, NULL }
};

static blit_menu_t main_menu;
static blit_menu_t *active_menu = NULL;

/**
 * @brief Initializes the UI test application.
 */
void test_ui_init(void) {
    blit_menu_init(&main_menu, "SYSTEM SETTINGS", main_menu_items, 4);
}

/**
 * @brief Updates the UI test application.
 */
void test_ui_update(uint32_t time) {
    (void)time;

    if (menu_active) {
        if (!blit_menu_update(&active_menu)) {
            menu_active = false;
            active_menu = NULL;
        }
    } else {
        if (blit_buttons_pressed(BLIT_BUTTON_MENU)) {
            menu_active = true;
            active_menu = &main_menu;
        }
    }
}

/**
 * @brief Renders the UI test application.
 */
void test_ui_render(uint32_t time) {
    (void)time;

    // Background pattern to show something being rendered
    blit_fb.pen = blit_pen_init(20, 20, 50, 255);
    blit_surface_clear(&blit_fb);
    
    blit_fb.pen = blit_pen_init(40, 40, 80, 255);
    for (int i = 0; i < blit_fb.bounds.w; i += 20) {
        blit_rect_t r = { i, 0, 1, blit_fb.bounds.h };
        blit_surface_fill_rect(&blit_fb, r);
    }

    blit_fb.pen = blit_pen_init(255, 255, 255, 255);
    blit_point_t p = blit_point_init(blit_fb.bounds.w / 2, blit_fb.bounds.h / 2);
    blit_surface_text(&blit_fb, "PRESS 'MENU' TO OPEN SETTINGS", &blit_minimal_font, p, true, BLIT_ALIGN_CENTER_CENTER);

    // If we are in the menu, it will cover the screen
    if (menu_active) {
        blit_menu_render(active_menu, &blit_fb);
    }
}

const blit_app_t app_test_ui = {
    .init = test_ui_init,
    .update = test_ui_update,
    .render = test_ui_render
};
