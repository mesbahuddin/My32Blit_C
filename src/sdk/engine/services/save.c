#include "save.h"
#include "file.h"
#include "app_manager.h"
#include "logger/logger.h"
#include <stdio.h>
#include <string.h>

#define MAX_SLOT 9

static bool get_save_path(char *out_path, int slot) {
    const blit_app_t *app = blit_app_manager_get_app();
    if (!app || !app->id) return false;

    if (slot >= 0 && slot <= MAX_SLOT)
        snprintf(out_path, 256, "/save/%s/save%d.dat", app->id, slot);
    else
        snprintf(out_path, 256, "/save/%s/save.dat", app->id);
    return true;
}

static void ensure_save_dir(const char *app_id) {
    blit_file_mkdir("/save");
    char dir_path[256];
    snprintf(dir_path, sizeof(dir_path), "/save/%s", app_id);
    blit_file_mkdir(dir_path);
}

bool blit_save_data(const void *data, uint32_t size, int slot) {
    const blit_app_t *app = blit_app_manager_get_app();
    if (!app || !app->id) return false;

    ensure_save_dir(app->id);

    char path[256];
    if (!get_save_path(path, slot)) return false;

    LOG_INFO("SAVE", "Saving %d bytes to %s (slot=%d)", (int)size, path, slot);

    blit_file_t f = blit_file_open(path, BLIT_FILE_WRITE);
    if (!f.fh) {
        LOG_ERROR("SAVE", "Failed to open %s for writing", path);
        return false;
    }

    int32_t written = blit_file_write(&f, 0, size, data);
    blit_file_close(&f);

    return (uint32_t)written == size;
}

bool blit_load_data(void *data, uint32_t size, int slot) {
    char path[256];
    if (!get_save_path(path, slot)) return false;

    blit_file_t f = blit_file_open(path, BLIT_FILE_READ);
    if (!f.fh) return false;

    if (f.size < size) {
        LOG_WARN("SAVE", "Save file %s smaller than requested (%d < %d)", path, (int)f.size, (int)size);
        size = f.size;
    }

    int32_t read = blit_file_read(&f, 0, size, data);
    blit_file_close(&f);

    return (uint32_t)read == size;
}

bool blit_remove_save(int slot) {
    char path[256];
    if (!get_save_path(path, slot)) return false;
    return blit_file_remove(path);
}
