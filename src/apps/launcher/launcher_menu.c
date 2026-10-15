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
#include "flash_status.h"
#include "usb_manager.h"
#include "input.h"
#include "logger/logger.h"
#include "core/quadspi.h"
#include "brd/display.h"
#include "bsp.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TAG "LAUNCHER"

static int selected_game = 0;
static bool installing, install_error;
static char install_name[48];
static flash_status_t install_failure;
static uint32_t progress_draw_time;
static flash_stage_t progress_draw_stage;
static flash_operation_t progress_draw_operation;
static bool progress_draw_valid;

/* Runs synchronously from the foreground storage loops. Only resident code,
 * font data and framebuffer operations are used while QSPI is indirect. */
void flash_status_changed(const flash_status_t *status) {
    if (!installing || status->error) return;
    uint32_t now = HAL_GetTick();
    if (progress_draw_valid && progress_draw_stage == status->stage &&
        progress_draw_operation == status->operation && now - progress_draw_time < 100u &&
        (!status->total || status->completed < status->total)) return;
    progress_draw_valid = true;
    progress_draw_time = now;
    progress_draw_stage = status->stage;
    progress_draw_operation = status->operation;
    blit_fb.pen = (blit_pen_t){20, 20, 25, 255};
    blit_surface_clear(&blit_fb);
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    blit_surface_text(&blit_fb, status->operation == FLASH_OP_PACKAGE ? "INSTALLING GAME" : "PREPARING GAME DATA",
        &blit_minimal_font, blit_point_init(160, 35), true, BLIT_ALIGN_CENTER_H);
    blit_surface_text(&blit_fb, install_name, &blit_minimal_font, blit_point_init(160, 60), true, BLIT_ALIGN_CENTER_H);
    blit_surface_text(&blit_fb, flash_stage_name(status->stage), &blit_minimal_font,
        blit_point_init(160, 95), true, BLIT_ALIGN_CENTER_H);
    uint32_t percent = status->total ? (uint32_t)((uint64_t)status->completed * 100u / status->total) : 0;
    char detail[64];
    if (status->total) snprintf(detail, sizeof(detail), "%lu%%  %lu / %lu", (unsigned long)percent,
        (unsigned long)status->completed, (unsigned long)status->total);
    else snprintf(detail, sizeof(detail), "PLEASE WAIT");
    blit_surface_text(&blit_fb, detail, &blit_minimal_font, blit_point_init(160, 120), true, BLIT_ALIGN_CENTER_H);
    blit_fb.pen = (blit_pen_t){45, 55, 65, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(20, 145, 280, 14));
    blit_fb.pen = (blit_pen_t){0, 180, 220, 255};
    blit_surface_fill_rect(&blit_fb, blit_rect_init(20, 145, percent * 280u / 100u, 14));
    blit_fb.pen = (blit_pen_t){180, 185, 195, 255};
    blit_surface_text(&blit_fb, "KEEP SD INSERTED / POWER ON", &blit_minimal_font,
        blit_point_init(160, 190), true, BLIT_ALIGN_CENTER_H);
    bsp_watchdog_kick();
    bsp_display_flip();
}

static void installation_failed(void) {
    install_failure = *flash_status_get();
    installing = false;
    install_error = true;
    bsp_usb_set_msc_switch_enabled(true);
}

static void render_install_error(void) {
    blit_fb.pen = (blit_pen_t){255, 100, 90, 255};
    blit_surface_text(&blit_fb, "INSTALL FAILED", &blit_minimal_font,
        blit_point_init(160, 25), true, BLIT_ALIGN_CENTER_H);
    blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
    const char *lines[] = {install_name,
        install_failure.operation == FLASH_OP_PACKAGE ? "GAME PACKAGE" : "GAME DATA",
        flash_stage_name(install_failure.stage), flash_error_name(install_failure.error),
        flash_error_hint(install_failure.error),
        install_failure.flash_touched ? "FLASH MAY BE PARTIAL: RETRY INSTALL" : "NO FLASH ERASE STARTED",
        "B: BACK TO LAUNCHER"};
    for (unsigned i = 0; i < sizeof(lines) / sizeof(*lines); ++i)
        blit_surface_text(&blit_fb, lines[i], &blit_minimal_font,
            blit_point_init(160, 55 + i * 23), true, BLIT_ALIGN_CENTER_H);
}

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
    installing = install_error = false;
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
    flash_status_start(FLASH_OP_ASSET);
    FIL file;
    for (unsigned i = 0; i < count; ++i) {
        FRESULT result = f_open(&file, paths[i], FA_READ);
        if (result == FR_NO_FILE || result == FR_NO_PATH) continue;
        if (result != FR_OK) { flash_status_fail(FLASH_ERROR_OPEN); flash_status_finish(false); return false; }
        if (f_close(&file) != FR_OK) { flash_status_fail(FLASH_ERROR_CLOSE); flash_status_finish(false); return false; }
        return flash_cache_file(paths[i], offset);
    }
    flash_status_fail(FLASH_ERROR_ASSET_MISSING);
    flash_status_finish(false);
    return false;
}

static void launcher_update(uint32_t time) {
    (void)time;
    if (install_error) {
        if (blit_buttons_pressed(BLIT_BUTTON_B)) install_error = false;
        return;
    }
    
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

            snprintf(install_name, sizeof(install_name), "%.40s", game_list[selected_game].filename);
            installing = true;
            progress_draw_valid = false;
            bsp_usb_set_msc_switch_enabled(false);

            /* Reject a bad package before touching either its code or assets. */
            if (!flash_validate_from_sd(path, 0)) {
                installation_failed();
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
                installation_failed();
                return;
            }

            if (flash_install_from_sd(path, 0)) {
                installing = false;
                bsp_usb_set_msc_switch_enabled(true);
                blit_app_set_source_path(path);
                blit_app_launch_from_flash(0);
            } else {
                installation_failed();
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
    if (install_error) { render_install_error(); return; }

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
