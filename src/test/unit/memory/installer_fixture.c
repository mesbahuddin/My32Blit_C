#include "ff.h"
#include "core/quadspi.h"
#include "flash_installer.h"
#include "flash_storage.h"
#include "flash_status.h"
#include <stdlib.h>
#include <string.h>

uint8_t installer_input[131072], installer_output[131072], installer_buffer[4096];
uint32_t installer_size, installer_target, installer_peak_request;
uint32_t installer_erase_count, installer_write_count, installer_read_count, installer_watchdog_count;
uint32_t installer_fail_alloc, installer_fail_read, installer_fail_copy, installer_fail_erase, installer_fail_write;
uint32_t installer_trace_count, installer_trace[512][6];
void flash_status_changed(const flash_status_t *s) {
    if (installer_trace_count >= 512) return;
    uint32_t *entry = installer_trace[installer_trace_count++];
    entry[0] = s->operation; entry[1] = s->stage; entry[2] = s->error;
    entry[3] = s->completed; entry[4] = s->total; entry[5] = s->flash_touched;
}
uint32_t installer_test_status(unsigned field) {
    const flash_status_t *s = flash_status_get();
    switch (field) {
        case 0: return s->operation; case 1: return s->stage; case 2: return s->error;
        case 3: return s->completed; case 4: return s->total; case 5: return s->flash_touched;
        default: return 0;
    }
}

void *malloc(size_t count) {
    if (count > installer_peak_request) installer_peak_request = count;
    return installer_fail_alloc || count > sizeof(installer_buffer) ? NULL : installer_buffer;
}
void free(void *pointer) { (void)pointer; }
void *memset(void *pointer, int value, size_t count) {
    uint8_t *p = pointer; while (count--) *p++ = value; return pointer;
}
void *memcpy(void *dest, const void *src, size_t count) {
    uint8_t *d = dest; const uint8_t *s = src; while (count--) *d++ = *s++; return dest;
}
int memcmp(const void *left, const void *right, size_t count) {
    const uint8_t *l = left, *r = right; while (count--) { if (*l != *r) return *l - *r; ++l; ++r; } return 0;
}

uint8_t cache_record_data[20];
uint32_t cache_record_size, storage_blocked, storage_busy, storage_mapped;
uint32_t storage_fail_map, storage_fail_record, storage_fail_unlink, storage_fail_close;
uint32_t installer_fail_readback, installer_corrupt_readback, installer_fail_seek, installer_short_read;
uint32_t installer_fail_write_at, installer_fail_erase_at, installer_write_magic_count;

bool flash_storage_begin(void) {
    if (storage_blocked || storage_busy) return false;
    storage_busy = 1; return true;
}
void flash_storage_end(void) { storage_busy = 0; }
int is_qspi_memorymapped(void) { return storage_mapped; }
HAL_StatusTypeDef qspi_enable_memorymapped_mode(void) {
    if (storage_fail_map) return 1; storage_mapped = 1; return HAL_OK;
}
HAL_StatusTypeDef qspi_disable_memorymapped_mode(void) {
    if (storage_fail_map) return 1; storage_mapped = 0; return HAL_OK;
}
FRESULT f_open(FIL *file, const char *name, int mode) {
    file->kind = name[0] == '/'; file->position = 0;
    if (file->kind) {
        if (mode & FA_WRITE) { cache_record_size = 0; }
        else if (!cache_record_size) return FR_NO_FILE;
        file->size = cache_record_size;
    } else file->size = installer_size;
    return FR_OK;
}
FRESULT f_close(FIL *file) { (void)file; return storage_fail_close ? 1 : FR_OK; }
FRESULT f_lseek(FIL *file, uint32_t position) {
    if (installer_fail_seek || position > file->size) return 1;
    file->position = position; return FR_OK;
}
FRESULT f_read(FIL *file, void *dest, UINT count, UINT *received) {
    ++installer_read_count; *received = 0;
    if (installer_read_count == installer_fail_read || (installer_fail_copy && installer_erase_count && !file->kind)) return 1;
    if (count > file->size - file->position) count = file->size - file->position;
    if (installer_short_read && count) --count;
    const uint8_t *source = file->kind ? cache_record_data : installer_input;
    memcpy(dest, source + file->position, count);
    file->position += count; *received = count; return FR_OK;
}
FRESULT f_write(FIL *file, const void *data, UINT count, UINT *written) {
    *written = 0;
    if (!file->kind || storage_fail_record || count > sizeof(cache_record_data)) return 1;
    memcpy(cache_record_data, data, count); cache_record_size = count;
    *written = count; return FR_OK;
}
FRESULT f_unlink(const char *path) {
    (void)path;
    if (storage_fail_unlink) return 1;
    cache_record_size = 0; return FR_OK;
}
FRESULT f_mkdir(const char *path) { (void)path; return FR_OK; }
/* No formatted output is inspected by this fixture. */
int snprintf(char *dest, size_t count, const char *format, ...) {
    (void)format; if (count) dest[0] = '/'; if (count > 1) dest[1] = 0; return 1;
}
HAL_StatusTypeDef qspi_sector_erase(uint32_t offset) {
    ++installer_erase_count;
    if (installer_fail_erase || installer_erase_count == installer_fail_erase_at ||
        offset < installer_target || offset - installer_target >= sizeof(installer_output)) return 1;
    storage_mapped = 0;
    memset(installer_output + offset - installer_target, 255, QSPI_FLASH_SECTOR_SIZE); return HAL_OK;
}
HAL_StatusTypeDef qspi_write_buffer(size_t offset, const uint8_t *data, size_t count) {
    ++installer_write_count;
    if (installer_fail_write || installer_write_count == installer_fail_write_at ||
        offset < installer_target || offset - installer_target + count > sizeof(installer_output)) return 1;
    if (offset == installer_target && count == 4) ++installer_write_magic_count;
    for (size_t i = 0; i < count; ++i) installer_output[offset - installer_target + i] &= data[i];
    return HAL_OK;
}
HAL_StatusTypeDef qspi_read_buffer(size_t offset, uint8_t *data, size_t count) {
    if (installer_fail_readback || offset < installer_target || offset - installer_target + count > sizeof(installer_output)) return 1;
    memcpy(data, installer_output + offset - installer_target, count);
    if (installer_corrupt_readback && count > 8) data[8] ^= 1;
    return HAL_OK;
}
void bsp_watchdog_kick(void) { ++installer_watchdog_count; }
uint32_t installer_test_install(uint32_t offset) {
    installer_target = offset;
    return flash_install_from_sd("fixture.blit", offset);
}
uint32_t cache_test_install(uint32_t offset) {
    installer_target = offset;
    return flash_cache_file("asset.bin", offset);
}

uint32_t installer_test_validate(uint32_t offset) {
    return flash_validate_from_sd("fixture.blit", offset);
}
