/**
 * @file    file.c
 * @brief   High-level filesystem abstraction for 32Blit.
 * @details Wraps the FatFS middleware into a simplified API for the game engine.
 *          Features:
 *          - Static file handle pooling to prevent dynamic memory allocation.
 *          - Transparent seeking and buffered I/O.
 *          - Directory listing and file metadata retrieval.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "file.h"
#include "app_manager.h"
#include "save.h"
#include "ff.h"
#include "logger/logger.h"
#include <string.h>
#include <stdio.h>

#define MAX_OPEN_FILES 8 ///< Maximum number of simultaneous open files

/* --- Internal State --- */
static FIL _file_pool[MAX_OPEN_FILES];            ///< Pre-allocated FatFS file objects
static bool _file_in_use[MAX_OPEN_FILES] = {false};
static bool _file_append[MAX_OPEN_FILES]; ///< Usage tracking for the pool

/**
 * @brief  Opens a file from the SD card.
 * @param  filename Path to the file.
 * @param  mode     Open mode (Read, Write, Append).
 * @return blit_file_t handle. check .fh for NULL on failure.
 */
blit_file_t blit_file_open(const char *filename, int mode) {
    blit_file_t res = {NULL, 0};
    int pool_idx = -1;

    // Find a free slot in the pre-allocated pool
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!_file_in_use[i]) {
            pool_idx = i;
            break;
        }
    }

    if (pool_idx == -1) {
        LOG_ERROR("FILE", "Maximum open files reached (%d)", MAX_OPEN_FILES);
        return res;
    }

    // Map blit modes to FatFS modes
    BYTE ff_mode = 0;
    if (mode & BLIT_FILE_READ)  ff_mode |= FA_READ;
    if (mode & BLIT_FILE_APPEND) ff_mode |= FA_WRITE | FA_OPEN_APPEND;
    else if (mode & BLIT_FILE_WRITE) ff_mode |= FA_WRITE | FA_CREATE_ALWAYS;

    if (f_open(&_file_pool[pool_idx], filename, ff_mode) == FR_OK) {
        _file_in_use[pool_idx] = true;
        _file_append[pool_idx] = (mode & BLIT_FILE_APPEND) != 0;
        res.fh = &_file_pool[pool_idx];
        res.size = f_size(&_file_pool[pool_idx]);
    }

    return res;
}

/**
 * @brief  Closes an open file and returns the handle to the pool.
 */
bool blit_file_close_checked(blit_file_t *file) {
    if (!file || !file->fh) return false;
    FIL *f = (FIL *)file->fh;
    bool ok = f_close(f) == FR_OK;

    // Release slot in pool
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (&_file_pool[i] == f) {
            _file_in_use[i] = false;
            break;
        }
    }

    file->fh = NULL;
    file->size = 0;
    return ok;
}
void blit_file_close(blit_file_t *file) { (void)blit_file_close_checked(file); }
void blit_file_close_all(void) {
    for (unsigned i = 0; i < MAX_OPEN_FILES; ++i) {
        if (_file_in_use[i]) {
            blit_file_t file = {&_file_pool[i], 0};
            if (!blit_file_close_checked(&file)) LOG_ERROR("FILE", "Close failed during app switch");
        }
    }
}

/**
 * @brief  Reads data from a file at a specific offset.
 * @return Number of bytes read, or -1 on error.
 */
int32_t blit_file_read(blit_file_t *file, uint32_t offset, uint32_t length, void *buffer) {
    if (!file || !file->fh) return -1;

    FIL *f = (FIL *)file->fh;
    // Seek if needed
    if (f_tell(f) != offset) {
        if (f_lseek(f, offset) != FR_OK) return -1;
    }

    UINT br;
    if (f_read(f, buffer, length, &br) == FR_OK) {
        return (int32_t)br;
    }

    return -1;
}

/**
 * @brief  Writes data to a file at a specific offset.
 * @return Number of bytes written, or -1 on error.
 */
int32_t blit_file_write(blit_file_t *file, uint32_t offset, uint32_t length, const void *buffer) {
    if (!file || !file->fh) return -1;

    FIL *f = (FIL *)file->fh;
    for (unsigned i = 0; i < MAX_OPEN_FILES; ++i)
        if (&_file_pool[i] == f && _file_append[i]) { offset = f_size(f); break; }
    // Seek if needed
    if (f_tell(f) != offset) {
        if (f_lseek(f, offset) != FR_OK) return -1;
    }

    UINT bw;
    if (f_write(f, buffer, length, &bw) == FR_OK) {
        file->size = f_size(f);
        return (int32_t)bw;
    }

    return -1;
}

/**
 * @brief  Checks if a file exists on the filesystem.
 */
bool blit_file_exists(const char *filename) {
    FILINFO fno;
    return f_stat(filename, &fno) == FR_OK;
}

/**
 * @brief  Lists contents of a directory.
 * @param  path      Directory to scan.
 * @param  out       Output array for file info.
 * @param  max_count Maximum number of entries to return.
 * @return Total count of files found, or -1 on error.
 */
int32_t blit_file_list(const char *path, blit_file_info_t *out, uint32_t max_count) {
    DIR dir;
    FILINFO fno;
    FRESULT res;
    int32_t count = 0;

    res = f_opendir(&dir, path);
    if (res != FR_OK) {
        LOG_ERROR("FILE", "f_opendir failed: %d", res);
        return -1;
    }

    while (count < (int32_t)max_count) {
        res = f_readdir(&dir, &fno);
        if (res != FR_OK || fno.fname[0] == 0) break;

        // Filter out system/hidden files
        if (fno.fattrib & AM_HID) continue;

        strncpy(out[count].name, fno.fname, 127);
        out[count].name[127] = '\0';
        out[count].size = fno.fsize;
        out[count].is_dir = (fno.fattrib & AM_DIR) != 0;
        
        count++;
    }

    f_closedir(&dir);
    return count;
}

bool blit_file_mkdir(const char *path) {
    FRESULT res = f_mkdir(path);
    return (res == FR_OK || res == FR_EXIST);
}

bool blit_file_remove(const char *filename) {
    return f_unlink(filename) == FR_OK;
}

bool blit_file_rename(const char *old_name, const char *new_name) {
    return f_rename(old_name, new_name) == FR_OK;
}

bool blit_directory_exists(const char *path) {
    FILINFO fno;
    if (f_stat(path, &fno) != FR_OK) return false;
    return (fno.fattrib & AM_DIR) != 0;
}

bool blit_get_save_path(char *out_path, uint32_t max_len) {
    const char *identity = blit_save_current_identity();
    if (!identity || !out_path || !max_len) return false;
    int length = snprintf(out_path, max_len, "/save/%s", identity);
    return length >= 0 && (uint32_t)length < max_len;
}

// --- In-memory file ---

void blit_memfile_open(blit_memfile_t *mf, uint8_t *buf, uint32_t size, bool writable) {
    mf->data = buf;
    mf->size = size;
    mf->pos = 0;
    mf->writable = writable;
}

int32_t blit_memfile_read(blit_memfile_t *mf, void *dst, uint32_t len) {
    uint32_t avail = mf->size - mf->pos;
    if (len > avail) len = avail;
    if (len == 0) return 0;
    memcpy(dst, mf->data + mf->pos, len);
    mf->pos += len;
    return (int32_t)len;
}

int32_t blit_memfile_write(blit_memfile_t *mf, const void *src, uint32_t len) {
    if (!mf->writable) return -1;
    uint32_t space = mf->size - mf->pos;
    if (len > space) len = space;
    if (len == 0) return 0;
    memcpy(mf->data + mf->pos, src, len);
    mf->pos += len;
    return (int32_t)len;
}

int32_t blit_memfile_seek(blit_memfile_t *mf, int32_t offset, int whence) {
    int32_t new_pos;
    if (whence == BLIT_SEEK_SET) new_pos = offset;
    else if (whence == BLIT_SEEK_CUR) new_pos = (int32_t)mf->pos + offset;
    else if (whence == BLIT_SEEK_END) new_pos = (int32_t)mf->size + offset;
    else return -1;

    if (new_pos < 0) new_pos = 0;
    if ((uint32_t)new_pos > mf->size) new_pos = (int32_t)mf->size;
    mf->pos = (uint32_t)new_pos;
    return new_pos;
}
