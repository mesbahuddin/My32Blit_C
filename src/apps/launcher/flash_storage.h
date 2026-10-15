#ifndef BLIT_FLASH_STORAGE_H
#define BLIT_FLASH_STORAGE_H
#include <stdbool.h>
#include <stdint.h>

#define BLIT_APP_PARTITION_SIZE 0x800000u
#define BLIT_DOOM_ASSET_OFFSET 0x800000u
#define BLIT_POP_ASSET_OFFSET 0x1000000u

/* Mutations are allowed only in idle firmware/launcher context, never XIP. */
bool flash_storage_begin(void);
void flash_storage_end(void);
bool flash_cache_file(const char *path, uint32_t offset);
#ifdef BLIT_STORAGE_SELF_TEST
extern volatile uint32_t blit_storage_fail_copy_after;
extern volatile uint32_t blit_storage_test_erases;
#endif
#endif
