#include "ff.h"
#include "core/quadspi.h"
#include "flash_installer.h"
#include <stdlib.h>
#include <string.h>

uint8_t installer_input[32768], installer_output[16384], installer_buffer[4096];
uint32_t installer_size, installer_target, installer_peak_request;
uint32_t installer_erase_count, installer_write_count, installer_read_count, installer_watchdog_count;
uint32_t installer_fail_alloc, installer_fail_read, installer_fail_copy, installer_fail_erase, installer_fail_write;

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
FRESULT f_open(FIL *file, const char *name, int mode) {
    (void)name; (void)mode; file->position = 0; file->size = installer_size; return FR_OK;
}
FRESULT f_close(FIL *file) { (void)file; return FR_OK; }
FRESULT f_lseek(FIL *file, uint32_t position) {
    if (position > file->size) return 1; file->position = position; return FR_OK;
}
FRESULT f_read(FIL *file, void *dest, UINT count, UINT *received) {
    ++installer_read_count;
    *received = 0;
    if (installer_read_count == installer_fail_read || (installer_fail_copy && installer_erase_count)) return 1;
    if (count > file->size - file->position) count = file->size - file->position;
    memcpy(dest, installer_input + file->position, count);
    file->position += count; *received = count; return FR_OK;
}
HAL_StatusTypeDef qspi_sector_erase(uint32_t offset) {
    ++installer_erase_count;
    if (installer_fail_erase || offset != installer_target) return 1;
    memset(installer_output, 255, sizeof(installer_output)); return HAL_OK;
}
HAL_StatusTypeDef qspi_write_buffer(size_t offset, const uint8_t *data, size_t count) {
    ++installer_write_count;
    if (installer_fail_write || offset < installer_target || offset - installer_target + count > sizeof(installer_output)) return 1;
    memcpy(installer_output + offset - installer_target, data, count); return HAL_OK;
}
void bsp_watchdog_kick(void) { ++installer_watchdog_count; }
uint32_t installer_test_install(uint32_t offset) {
    installer_target = offset;
    return flash_install_from_sd("fixture.blit", offset);
}
