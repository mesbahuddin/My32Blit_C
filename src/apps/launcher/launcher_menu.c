#include "launcher_menu.h"
#include "engine.h"
#include "graphics/surface.h"
#include "graphics/text.h"
#include "graphics/primitive.h"
#include "game_browser.h"
#include "app_launcher.h"
#include "flash_installer.h"
#include "usb_manager.h"
#include "input.h"
#include "logger/logger.h"
#include "core/quadspi.h"
#include "brd/display.h"   /* bsp_display_flip (P5 b46: pre-install Loading) */
#include "bsp.h"
#include <stdio.h>
#include <string.h>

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

static void check_and_flash_doom_wad(void) {
    FIL file;
    const char *paths[] = {
        "/games/doom-data/doom1.wad",
        "/doom-data/doom1.wad",
        "/doom1.wad"
    };
    
    FRESULT res = FR_NO_FILE;
    for (int i = 0; i < 3; i++) {
        res = f_open(&file, paths[i], FA_READ);
        if (res == FR_OK) {
            LOG_INFO("LAUNCHER", "Found Doom WAD at %s", paths[i]);
            break;
        }
    }
    
    if (res != FR_OK) {
        LOG_ERROR("LAUNCHER", "Doom WAD not found on SD card!");
        return;
    }
    
    uint32_t wad_size = f_size(&file);
    uint8_t sd_hdr[12];
    UINT read_bytes;
    f_read(&file, sd_hdr, 12, &read_bytes);
    
    // Ensure QSPI is in memory-mapped mode before reading from flash pointer
    bool qspi_was_mapped = is_qspi_memorymapped();
    if (!qspi_was_mapped) {
        qspi_enable_memorymapped_mode();
    }
    
    // Read from QSPI flash at 8MB offset
    uint8_t *flash_ptr = (uint8_t *)(0x90000000 + 0x800000);
    bool match = true;
    if (read_bytes == 12) {
        for (int i = 0; i < 12; i++) {
            if (flash_ptr[i] != sd_hdr[i]) {
                match = false;
                break;
            }
        }
    } else {
        match = false;
    }
    
    if (!match) {
        LOG_INFO("LAUNCHER", "Doom WAD not in QSPI or mismatched. Flashing to QSPI (8MB offset)...");
        
        qspi_disable_memorymapped_mode();
        
        LOG_INFO("LAUNCHER", "Erasing sectors...");
        for (uint32_t offset = 0; offset < wad_size; offset += 64 * 1024) {
            qspi_sector_erase(0x800000 + offset);
        }
        
        LOG_INFO("LAUNCHER", "Copying WAD chunks to QSPI...");
        uint8_t *copy_buf = malloc(4 * 1024);
        if (copy_buf) {
            uint32_t bytes_written = 0;
            f_lseek(&file, 0); // rewind
            while (bytes_written < wad_size) {
                uint32_t to_read = wad_size - bytes_written;
                if (to_read > 4 * 1024) to_read = 4 * 1024;
                
                f_read(&file, copy_buf, to_read, &read_bytes);
                qspi_write_buffer(0x800000 + bytes_written, copy_buf, to_read);
                bytes_written += to_read;
            }
            free(copy_buf);
            LOG_INFO("LAUNCHER", "Flashing complete!");
        } else {
            LOG_ERROR("LAUNCHER", "Failed to allocate copy buffer!");
        }
        
        qspi_enable_memorymapped_mode();
    } else {
        LOG_INFO("LAUNCHER", "Doom WAD already cached in QSPI flash.");
    }
    
    f_close(&file);
}

/* PoP asset blob: same WAD-caching pattern at a distinct offset.
 * Pop.blob packs frank-prince's unpacked prince/ tree (NO PRINCE.DAT).
 * Flashed to 16 MB so it coexists with DOOM's WAD at 8 MB. The PoP app
 * reads it as a zero-copy XIP region — it must NOT cache in-app, because
 * the app itself runs XIP from QSPI and disabling memory-mapped mode
 * mid-flash would fault the app's own code. */
#define POP_BLOB_FLASH_OFFSET 0x1000000

static void check_and_flash_pop_blob(void) {
    FIL file;
    const char *paths[] = {
        "/pop/pop.blob",
        "/games/pop-data/pop.blob",
        "/pop.blob"
    };

    FRESULT res = FR_NO_FILE;
    for (int i = 0; i < 3; i++) {
        res = f_open(&file, paths[i], FA_READ);
        if (res == FR_OK) {
            LOG_INFO("LAUNCHER", "Found PoP asset blob at %s", paths[i]);
            break;
        }
    }

    if (res != FR_OK) {
        LOG_ERROR("LAUNCHER", "pop.blob not found on SD card!");
        return;
    }

    uint32_t blob_size = f_size(&file);
    uint8_t sd_hdr[12];
    UINT read_bytes;
    f_read(&file, sd_hdr, 12, &read_bytes);

    // Ensure QSPI is in memory-mapped mode before reading from flash pointer
    bool qspi_was_mapped = is_qspi_memorymapped();
    if (!qspi_was_mapped) {
        qspi_enable_memorymapped_mode();
    }

    // Read from QSPI flash at 16MB offset
    uint8_t *flash_ptr = (uint8_t *)(0x90000000 + POP_BLOB_FLASH_OFFSET);
    bool match = true;
    if (read_bytes == 12) {
        for (int i = 0; i < 12; i++) {
            if (flash_ptr[i] != sd_hdr[i]) {
                match = false;
                break;
            }
        }
    } else {
        match = false;
    }

    if (!match) {
        LOG_INFO("LAUNCHER", "pop.blob not in QSPI or mismatched. Flashing to QSPI (16MB offset)...");

        qspi_disable_memorymapped_mode();

        LOG_INFO("LAUNCHER", "Erasing sectors...");
        for (uint32_t offset = 0; offset < blob_size; offset += 64 * 1024) {
            qspi_sector_erase(POP_BLOB_FLASH_OFFSET + offset);
            bsp_watchdog_kick();
        }

        LOG_INFO("LAUNCHER", "Copying blob chunks to QSPI...");
        uint8_t *copy_buf = malloc(4 * 1024);
        if (copy_buf) {
            uint32_t bytes_written = 0;
            f_lseek(&file, 0); // rewind
            while (bytes_written < blob_size) {
                uint32_t to_read = blob_size - bytes_written;
                if (to_read > 4 * 1024) to_read = 4 * 1024;

                f_read(&file, copy_buf, to_read, &read_bytes);
                qspi_write_buffer(POP_BLOB_FLASH_OFFSET + bytes_written, copy_buf, to_read);
                bytes_written += to_read;
                bsp_watchdog_kick();
            }
            free(copy_buf);
            LOG_INFO("LAUNCHER", "Blob flashing complete!");
        } else {
            LOG_ERROR("LAUNCHER", "Failed to allocate copy buffer!");
        }

        qspi_enable_memorymapped_mode();
    } else {
        LOG_INFO("LAUNCHER", "pop.blob already cached in QSPI flash.");
    }

    f_close(&file);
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

            if (strstr(path, "doom.blit") != NULL) {
                check_and_flash_doom_wad();
            }
            
            if (strstr(path, "pop.blit") != NULL) {
                check_and_flash_pop_blob();
            }
            
            if (flash_install_from_sd(path, 0)) {
                qspi_enable_memorymapped_mode();
                blit_app_launch_from_flash(0);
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
