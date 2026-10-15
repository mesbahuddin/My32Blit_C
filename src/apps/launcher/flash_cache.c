#include "flash_storage.h"
#include "flash_status.h"
#include "engine/crc32.h"
#include "core/quadspi.h"
#include "ff.h"
#include "bsp.h"
#include "logger/logger.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define BUFFER_SIZE 4096u
#define CACHE_MAGIC 0x33484351u /* QCH3 */
typedef struct { uint32_t magic, offset, size, crc, record_crc; } cache_record_t;
_Static_assert(sizeof(cache_record_t) == 20, "Cache record layout");

static bool read_exact(FIL *file, void *data, UINT size) {
    UINT got = 0;
    return f_read(file, data, size, &got) == FR_OK && got == size;
}
static bool read_record(const char *path, cache_record_t *record) {
    FIL file;
    if (f_open(&file, path, FA_READ) != FR_OK) return false;
    bool ok = f_size(&file) == sizeof(*record) && read_exact(&file, record, sizeof(*record));
    if (f_close(&file) != FR_OK) ok = false;
    return ok && record->magic == CACHE_MAGIC &&
        record->record_crc == ~blit_crc32_update(UINT32_MAX, record, 16);
}
static bool flash_crc(uint32_t offset, uint32_t size, uint8_t *buffer, uint32_t *result, flash_stage_t stage) {
    uint32_t crc = UINT32_MAX;
    flash_status_progress(stage, 0, size);
    for (uint32_t position = 0; position < size;) {
        UINT length = size - position < BUFFER_SIZE ? size - position : BUFFER_SIZE;
        if (qspi_read_buffer(offset + position, buffer, length) != HAL_OK) return false;
        crc = blit_crc32_update(crc, buffer, length);
        position += length;
        bsp_watchdog_kick();
        flash_status_progress(stage, position, size);
    }
    *result = ~crc;
    return true;
}

bool flash_cache_file(const char *path, uint32_t offset) {
    flash_status_start(FLASH_OP_ASSET);
    uint32_t capacity;
    if (offset == BLIT_DOOM_ASSET_OFFSET) capacity = BLIT_POP_ASSET_OFFSET - offset;
    else if (offset == BLIT_POP_ASSET_OFFSET) capacity = QSPI_FLASH_TOTAL_SIZE - offset;
    else { flash_status_fail(FLASH_ERROR_BOUNDS); flash_status_finish(false); return false; }
    if (!path || !flash_storage_begin()) {
        flash_status_fail(FLASH_ERROR_CONTEXT); flash_status_finish(false); return false;
    }
    bool success = false, file_open = false, was_mapped = is_qspi_memorymapped();
    uint8_t *buffer = NULL;
    FIL file;
    char record_path[48];
    snprintf(record_path, sizeof(record_path), "/settings/qspi%02lu.dat", (unsigned long)(offset >> 20));
#define CACHE_FAIL(error) do { flash_status_fail(error); goto done; } while (0)
    if (f_open(&file, path, FA_READ) != FR_OK) CACHE_FAIL(FLASH_ERROR_OPEN);
    file_open = true;
    uint32_t size = f_size(&file);
    if (!size || size > capacity) CACHE_FAIL(FLASH_ERROR_BOUNDS);
    buffer = malloc(BUFFER_SIZE);
    if (!buffer) CACHE_FAIL(FLASH_ERROR_MEMORY);
    uint32_t source_crc = UINT32_MAX;
    flash_status_progress(FLASH_STAGE_SOURCE, 0, size);
    for (uint32_t position = 0; position < size;) {
        UINT length = size - position < BUFFER_SIZE ? size - position : BUFFER_SIZE;
        if (!read_exact(&file, buffer, length)) CACHE_FAIL(FLASH_ERROR_READ);
        source_crc = blit_crc32_update(source_crc, buffer, length);
        position += length;
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_SOURCE, position, size);
    }
    source_crc = ~source_crc;
    cache_record_t record;
    bool known = read_record(record_path, &record) && record.offset == offset &&
        record.size == size && record.crc == source_crc;
    /* No app or audio callback can execute here: begin() enforces that context. */
    if (is_qspi_memorymapped() && qspi_disable_memorymapped_mode() != HAL_OK) CACHE_FAIL(FLASH_ERROR_MAP);
    uint32_t actual_crc;
    if (known && flash_crc(offset, size, buffer, &actual_crc, FLASH_STAGE_CACHE) && actual_crc == source_crc) {
        LOG_INFO("CACHE", "Verified cache hit at 0x%08lX (%lu bytes)", offset, size);
        success = true;
        goto done;
    }
    FRESULT result = f_mkdir("/settings");
    if (result != FR_OK && result != FR_EXIST) CACHE_FAIL(FLASH_ERROR_RECORD);
    /* Invalidate before erasing. A missing/truncated/old-version record forces
     * a recache, even when the legacy first 12 bytes happen to match. */
    result = f_unlink(record_path);
    if (result != FR_OK && result != FR_NO_FILE) CACHE_FAIL(FLASH_ERROR_RECORD);
    if (f_lseek(&file, 0) != FR_OK) CACHE_FAIL(FLASH_ERROR_READ);
    LOG_INFO("CACHE", "Refreshing 0x%08lX: %lu bytes CRC32 %08lX", offset, size, source_crc);
    uint32_t erase_size = (size + QSPI_FLASH_SECTOR_SIZE - 1u) / QSPI_FLASH_SECTOR_SIZE * QSPI_FLASH_SECTOR_SIZE;
    flash_status_progress(FLASH_STAGE_ERASE, 0, erase_size);
    for (uint32_t position = 0; position < size; position += QSPI_FLASH_SECTOR_SIZE) {
        flash_status_touch();
        if (qspi_sector_erase(offset + position) != HAL_OK) CACHE_FAIL(FLASH_ERROR_ERASE);
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_ERASE, position + QSPI_FLASH_SECTOR_SIZE, erase_size);
    }
    uint32_t copied_crc = UINT32_MAX;
    flash_status_progress(FLASH_STAGE_WRITE, 0, size);
    for (uint32_t position = 0; position < size;) {
        UINT length = size - position < BUFFER_SIZE ? size - position : BUFFER_SIZE;
        if (!read_exact(&file, buffer, length)) CACHE_FAIL(FLASH_ERROR_READ);
#ifdef BLIT_STORAGE_SELF_TEST
        if (position >= blit_storage_fail_copy_after) CACHE_FAIL(FLASH_ERROR_READ);
#endif
        copied_crc = blit_crc32_update(copied_crc, buffer, length);
        if (qspi_write_buffer(offset + position, buffer, length) != HAL_OK) CACHE_FAIL(FLASH_ERROR_WRITE);
        position += length;
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_WRITE, position, size);
    }
    if (~copied_crc != source_crc) CACHE_FAIL(FLASH_ERROR_CHANGED);
    if (!flash_crc(offset, size, buffer, &actual_crc, FLASH_STAGE_READBACK) || actual_crc != source_crc) CACHE_FAIL(FLASH_ERROR_READBACK);
    flash_status_progress(FLASH_STAGE_COMMIT, 0, 1);
    result = f_close(&file);
    file_open = false;
    if (result != FR_OK) CACHE_FAIL(FLASH_ERROR_CLOSE);
    record = (cache_record_t){CACHE_MAGIC, offset, size, source_crc, 0};
    record.record_crc = ~blit_crc32_update(UINT32_MAX, &record, 16);
    if (f_open(&file, record_path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK) CACHE_FAIL(FLASH_ERROR_RECORD);
    UINT written = 0;
    success = f_write(&file, &record, sizeof(record), &written) == FR_OK && written == sizeof(record);
    if (f_close(&file) != FR_OK) success = false;
    cache_record_t check;
    if (success) success = read_record(record_path, &check) && !memcmp(&check, &record, sizeof(record));
    if (!success) { flash_status_fail(FLASH_ERROR_RECORD); f_unlink(record_path); }
done:
    if (file_open && f_close(&file) != FR_OK) { flash_status_fail(FLASH_ERROR_CLOSE); success = false; }
    free(buffer);
    if (was_mapped && !is_qspi_memorymapped() && qspi_enable_memorymapped_mode() != HAL_OK) {
        flash_status_fail(FLASH_ERROR_MAP); success = false;
    }
    flash_storage_end();
    flash_status_finish(success);
    LOG_INFO("CACHE", "Cache %s at 0x%08lX", success ? "verified" : "failed", offset);
    return success;
#undef CACHE_FAIL
}
