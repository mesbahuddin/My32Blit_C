#include "launcher_menu.h"
#include "engine.h"
#include "app_manager.h"
#include "graphics/surface.h"
#include "graphics/text.h"
#include "graphics/primitive.h"
#include "game_browser.h"
#include "app_launcher.h"
#include "flash_installer.h"
#include "flash_storage.h"
#include "usb_manager.h"
#include "input.h"
#include "logger/logger.h"
#include "core/quadspi.h"
#include "brd/display.h"   /* bsp_display_flip (P5 b46: pre-install Loading) */
#include "bsp.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TAG "LAUNCHER"

static int selected_game = 0;

// Lazy Metadata for the selected game
static blit_metadata_t active_meta;
static bool meta_loaded = false;

// Delete confirmation state
static bool delete_confirm = false;
static int delete_index = -1;

static void reload_active_game(void) {
    if (game_count == 0) return;
    if (game_list[selected_game].is_directory) {
        meta_loaded = false;
        return;
    }
    
    // Reload Text Metadata (Title/Author)
    memset(&active_meta, 0, sizeof(active_meta));
    meta_loaded = blit_game_browser_get_metadata(selected_game, &active_meta);
}

static void launcher_init(void) {
    LOG_INFO(TAG, "Enhanced Launcher Initialized.");
    selected_game = 0;
    delete_confirm = false;

    // Re-enable MENU->MSC switch now that we're back in the launcher
    bsp_usb_set_msc_switch_enabled(true);
    
    if (game_count == 0) {
        blit_game_browser_scan();
    }
    
    reload_active_game();
}

#include "ff.h"
#include <stdlib.h>

static bool selected_game_is(const char *name) {
    const char *actual = game_list[selected_game].filename;
    while (*actual && *name) {
        if (tolower((unsigned char)*actual++) != tolower((unsigned char)*name++)) return false;
    }
    return *actual == *name;
}

static bool prepare_assets(const char *const *paths, unsigned count, uint32_t offset) {
    FIL file;
    for (unsigned i = 0; i < count; ++i) {
        FRESULT result = f_open(&file, paths[i], FA_READ);
        if (result == FR_NO_FILE || result == FR_NO_PATH) continue;
        if (result != FR_OK) return false;
        if (f_close(&file) != FR_OK) return false;
        return flash_cache_file(paths[i], offset);
    }
    return false;
}

static void launcher_update(uint32_t time) {
    (void)time;
    
    // Handle delete confirmation dialog
    if (delete_confirm) {
        if (blit_buttons_released(BLIT_BUTTON_A)) {
            // Confirm delete
            if (blit_game_browser_delete(delete_index)) {
                blit_game_browser_scan();
                if (selected_game >= game_count) selected_game = game_count - 1;
                if (selected_game < 0) selected_game = 0;
                reload_active_game();
            }
            delete_confirm = false;
        } else if (blit_buttons_pressed(BLIT_BUTTON_B)) {
            // Cancel delete
            delete_confirm = false;
        }
        return;
    }
    
    if (game_count == 0) return;
 
    bool selection_changed = false;
 
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_DOWN)) {
        selected_game++;
        if (selected_game >= game_count) selected_game = 0;
        selection_changed = true;
    }
    
    if (blit_buttons_pressed(BLIT_BUTTON_DPAD_UP)) {
        selected_game--;
        if (selected_game < 0) selected_game = game_count - 1;
        selection_changed = true;
    }
 
    if (selection_changed) {
        reload_active_game();
    }
 
    // Handle A button - navigate directories or launch game
    if (blit_buttons_pressed(BLIT_BUTTON_A)) {
        if (game_list[selected_game].is_directory) {
            // Navigate into directory or go up
            if (strcmp(game_list[selected_game].filename, "..") == 0) {
                if (blit_game_browser_go_up()) {
                    blit_game_browser_scan();
                    selected_game = 0;
                    reload_active_game();
                }
            } else {
                if (blit_game_browser_enter_directory(game_list[selected_game].filename)) {
                    blit_game_browser_scan();
                    selected_game = 0;
                    reload_active_game();
                }
            }
        } else {
            // Launch game
            char path[300];
            snprintf(path, sizeof(path), "%s/%s", current_directory, game_list[selected_game].filename);
            LOG_INFO(TAG, "Launching: %s", path);

            /* P5 (b46): show "Loading. . . ." BEFORE the blocking install —
             * the QSPI erase+write takes ~1.5 s with no render happening
             * (HW: "long interval until the Loading screen appeared" after
             * selecting the game). Drawn + flipped here so it stays on
             * screen for the whole install. */
            blit_fb.pen = (blit_pen_t){20, 20, 25, 255};
            blit_surface_clear(&blit_fb);
            blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
            blit_surface_text(&blit_fb, "Loading. . . .", &blit_minimal_font,
                              blit_point_init(160, 110), true, BLIT_ALIGN_CENTER_H);
            bsp_display_flip();

            /* Reject a bad package before touching either its code or assets. */
            if (!flash_validate_from_sd(path, 0)) {
                blit_app_manager_show_error_overlay("PACKAGE VERIFY FAILED", 3000);
                return;
            }
            bool assets_ok = true;
            if (selected_game_is("doom.blit")) {
                const char *paths[] = {"/games/doom-data/doom1.wad", "/doom-data/doom1.wad", "/doom1.wad"};
                assets_ok = prepare_assets(paths, 3, BLIT_DOOM_ASSET_OFFSET);
            }
            if (selected_game_is("pop.blit")) {
                const char *paths[] = {"/pop/pop.blob", "/games/pop-data/pop.blob", "/pop.blob"};
                assets_ok = prepare_assets(paths, 3, BLIT_POP_ASSET_OFFSET);
            }
            if (!assets_ok) {
                blit_app_manager_show_error_overlay("ASSET CACHE FAILED", 3000);
                return;
            }

            if (flash_install_from_sd(path, 0)) {
                blit_app_set_source_path(path);
                blit_app_launch_from_flash(0);
            } else {
                blit_app_manager_show_error_overlay("PACKAGE VERIFY/INSTALL FAILED", 3000);
            }
        }
    }
    
    // Handle Y button - delete game
    if (blit_buttons_pressed(BLIT_BUTTON_Y)) {
        if (!game_list[selected_game].is_directory) {
            delete_confirm = true;
            delete_index = selected_game;
        }
    }
}

static void launcher_render(uint32_t time) {
    (void)time;
    
    // Clear screen (Deep Charcoal Background)
    blit_fb.pen = (blit_pen_t){20, 20, 25, 255};
    blit_surface_clear(&blit_fb);

    // Header (Sleek Blue Bar)
    blit_fb.pen = (blit_pen_t){0, 100, 200, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 0, 320, 30));
    
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    char header[64];
    snprintf(header, sizeof(header), "32BLIT | %s", current_directory);
    blit_surface_text(&blit_fb, header, &blit_minimal_font, blit_point_init(10, 10), true, BLIT_ALIGN_LEFT);

    if (game_count == 0) {
        blit_surface_text(&blit_fb, "NO GAMES FOUND", &blit_minimal_font, blit_point_init(160, 120), true, BLIT_ALIGN_CENTER_H);
        return;
    }

    // List Rendering
    int start_y = 50;
    int line_height = 18;
    int max_visible = 8;
    
    int start_index = selected_game - (max_visible / 2);
    if (start_index < 0) start_index = 0;
    if (start_index > game_count - max_visible) start_index = game_count - max_visible;
    if (start_index < 0) start_index = 0;

    for (int i = 0; i < max_visible && (start_index + i) < game_count; i++) {
        int idx = start_index + i;
        int y = start_y + (i * line_height);
        
        if (idx == selected_game) {
            // Highlight bar
            blit_fb.pen = (blit_pen_t){0, 100, 200, 100};
            blit_surface_fill_rect(&blit_fb, blit_rect_init(5, y - 2, 310, 16));
            blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        } else {
            blit_fb.pen = (blit_pen_t){120, 120, 140, 255};
        }

        // Show directory indicator
        char display_name[280];
        if (game_list[idx].is_directory) {
            if (strcmp(game_list[idx].filename, "..") == 0) {
                snprintf(display_name, sizeof(display_name), "[..]");
            } else {
                snprintf(display_name, sizeof(display_name), "[%s]", game_list[idx].filename);
            }
        } else {
            strncpy(display_name, game_list[idx].filename, sizeof(display_name) - 1);
        }

        blit_surface_text(&blit_fb, display_name, &blit_minimal_font, blit_point_init(15, y), true, BLIT_ALIGN_LEFT);
    }

    // Selection Details Panel (Bottom)
    blit_fb.pen = (blit_pen_t){30, 30, 40, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 200, 320, 40));
    
    if (meta_loaded && !game_list[selected_game].is_directory) {
        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        blit_surface_text(&blit_fb, active_meta.title, &blit_minimal_font, blit_point_init(10, 208), true, BLIT_ALIGN_LEFT);
        
        char info[128];
        snprintf(info, sizeof(info), "By %s | v%s", active_meta.author, active_meta.version);
        blit_fb.pen = (blit_pen_t){150, 150, 170, 255};
        blit_surface_text(&blit_fb, info, &blit_minimal_font, blit_point_init(10, 222), true, BLIT_ALIGN_LEFT);
    }
    
    // Delete confirmation dialog
    if (delete_confirm) {
        // Darken background
        blit_fb.pen = (blit_pen_t){0, 0, 0, 180};
        blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 0, 320, 240));
        
        // Dialog box
        blit_fb.pen = (blit_pen_t){40, 40, 50, 255};
        blit_surface_fill_rect(&blit_fb, blit_rect_init(60, 90, 200, 60));
        
        blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
        char msg[64];
        snprintf(msg, sizeof(msg), "Delete %s?", game_list[delete_index].filename);
        blit_surface_text(&blit_fb, msg, &blit_minimal_font, blit_point_init(160, 105), true, BLIT_ALIGN_CENTER_H);
        
        blit_fb.pen = (blit_pen_t){200, 200, 200, 255};
        blit_surface_text(&blit_fb, "A:Yes  B:No", &blit_minimal_font, blit_point_init(160, 125), true, BLIT_ALIGN_CENTER_H);
    }
}

blit_app_t blit_launcher_app = {
    .name = "System Launcher",
    .init = launcher_init,
    .update = launcher_update,
    .render = launcher_render
};
