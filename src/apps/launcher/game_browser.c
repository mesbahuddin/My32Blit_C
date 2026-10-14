#include "game_browser.h"
#include "ff.h"
#include "logger/logger.h"
#include <string.h>
#include <stdio.h>
#include "engine/blit_executable.h"

#define TAG "BROWSER"

// Relocated to .sys_buf (RAM_D2) to save video memory
blit_game_info_t game_list[MAX_GAMES] __attribute__((section(".sys_buf")));
int game_count = 0;
char current_directory[MAX_PATH_LEN] = "/games";

// Reduced shared buffer (4KB is enough for text metadata)
static uint8_t blit_shared_buffer[4096] __attribute__((section(".sys_buf")));

int blit_game_browser_scan(void) {
    FRESULT res;
    DIR dir;
    static FILINFO fno;
    game_count = 0;

    LOG_INFO(TAG, "Scanning %s directory...", current_directory);

    res = f_opendir(&dir, current_directory);
    if (res != FR_OK) {
        LOG_WARN(TAG, "Failed to open %s (Error: %d). Creating it...", current_directory, res);
        f_mkdir(current_directory);
        return 0;
    }

    // Add ".." entry if not at root
    if (strcmp(current_directory, "/games") != 0 && game_count < MAX_GAMES) {
        strncpy(game_list[game_count].filename, "..", MAX_PATH_LEN - 1);
        game_list[game_count].is_directory = true;
        game_count++;
    }

    while (game_count < MAX_GAMES) {
        res = f_readdir(&dir, &fno);
        if (res != FR_OK || fno.fname[0] == 0) break;

        // Handle directories
        if (fno.fattrib & AM_DIR) {
            strncpy(game_list[game_count].filename, fno.fname, MAX_PATH_LEN - 1);
            game_list[game_count].is_directory = true;
            game_count++;
            continue;
        }

        // Handle .blit files
        char *ext = strrchr(fno.fname, '.');
        if (ext && strcasecmp(ext, ".blit") == 0) {
            strncpy(game_list[game_count].filename, fno.fname, MAX_PATH_LEN - 1);
            game_list[game_count].is_directory = false;
            game_count++;
        }
    }

    f_closedir(&dir);
    LOG_INFO(TAG, "Scan complete. Found %d items.", game_count);
    return game_count;
}

bool blit_game_browser_enter_directory(const char *dirname) {
    if (!dirname || strlen(dirname) == 0) return false;

    char new_path[MAX_PATH_LEN];
    snprintf(new_path, sizeof(new_path), "%s/%s", current_directory, dirname);

    // Verify directory exists
    DIR dir;
    if (f_opendir(&dir, new_path) != FR_OK) {
        LOG_WARN(TAG, "Cannot enter directory: %s", new_path);
        return false;
    }
    f_closedir(&dir);

    strncpy(current_directory, new_path, MAX_PATH_LEN - 1);
    LOG_INFO(TAG, "Entered directory: %s", current_directory);
    return true;
}

bool blit_game_browser_go_up(void) {
    // Find last slash
    char *last_slash = strrchr(current_directory, '/');
    if (!last_slash || last_slash == current_directory) {
        return false; // Already at root
    }

    // Don't go above /games
    if (strcmp(current_directory, "/games") == 0) {
        return false;
    }

    *last_slash = '\0';
    LOG_INFO(TAG, "Moved up to: %s", current_directory);
    return true;
}

bool blit_game_browser_get_metadata(int index, blit_metadata_t *metadata) {
    if (index < 0 || index >= game_count) return false;
    if (game_list[index].is_directory) return false;

    FIL file;
    char path[300];
    snprintf(path, sizeof(path), "%s/%s", current_directory, game_list[index].filename);

    if (f_open(&file, path, FA_READ) != FR_OK) return false;

    uint32_t fsize = f_size(&file);
    if (fsize < 8) { f_close(&file); return false; }

    // Locate metadata through the RELO/BLIT lengths, not a fixed tail window.
    uint32_t prefix[2], binary_start = 0;
    UINT br;
    if (f_read(&file, prefix, 8, &br) != FR_OK || br != 8) { f_close(&file); return false; }
    if (memcmp(prefix, "RELO", 4) == 0) {
        if (prefix[1] > (fsize - 8) / 4u) { f_close(&file); return false; }
        binary_start = 8 + prefix[1] * 4u;
    }
    blit_game_header_t header;
    if (binary_start > fsize || fsize - binary_start < sizeof(header) ||
        f_lseek(&file, binary_start) != FR_OK || f_read(&file, &header, sizeof(header), &br) != FR_OK ||
        br != sizeof(header) || header.magic != BLIT_GAME_MAGIC || header.end < 0x90000000u + sizeof(header)) {
        f_close(&file); return false;
    }
    uint32_t binary_size = header.end - 0x90000000u;
    if (binary_size > fsize - binary_start) { f_close(&file); return false; }
    uint32_t metadata_start = binary_start + binary_size;
    uint32_t read_size = fsize - metadata_start;
    if (read_size > sizeof(blit_shared_buffer)) read_size = sizeof(blit_shared_buffer);
    if (f_lseek(&file, metadata_start) != FR_OK ||
        f_read(&file, blit_shared_buffer, read_size, &br) != FR_OK || br != read_size) {
        f_close(&file); return false;
    }
    f_close(&file);

    return blit_metadata_parse_prefix(blit_shared_buffer, br, metadata);
}

bool blit_game_browser_delete(int index) {
    if (index < 0 || index >= game_count) return false;
    if (game_list[index].is_directory) return false;

    char path[300];
    snprintf(path, sizeof(path), "%s/%s", current_directory, game_list[index].filename);

    FRESULT res = f_unlink(path);
    if (res != FR_OK) {
        LOG_ERROR(TAG, "Failed to delete %s (Error: %d)", path, res);
        return false;
    }

    LOG_INFO(TAG, "Deleted: %s", path);
    return true;
}
