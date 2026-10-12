#include "flash_installer.h"
#include "ff.h"
#include "blit_executable.h"
#include "core/quadspi.h"
#include "logger/logger.h"
#include <string.h>
#include <stdlib.h>

/**
 * @file flash_installer.c
 * @brief Implementation of SD to QSPI flash installation with relocation patching.
 */

#define INSTALL_BUFFER_SIZE 4096
/* Bounded P1 peak: 8 KiB relocation table + 4 KiB copy buffer. */
#define MAX_INSTALL_RELOCS 2048u
#define TAG "INSTALLER"

static void apply_relocs(uint32_t file_offset, uint32_t flash_base_offset, uint8_t *buffer, size_t buf_len, const uint32_t *relocation_offsets, size_t num_relocs, size_t *cur_reloc_idx) {
    while (*cur_reloc_idx < num_relocs) {
        uint32_t reloc_off = relocation_offsets[*cur_reloc_idx];
        
        // If the relocation is beyond the current buffer, we're done with this chunk
        if (reloc_off >= file_offset + buf_len) {
            break;
        }
        
        // Apply relocation
        if (reloc_off >= file_offset) {
            uint32_t *ptr = (uint32_t *)(buffer + (reloc_off - file_offset));
            *ptr += flash_base_offset;
        }
        
        (*cur_reloc_idx)++;
    }
}

bool flash_install_from_sd(const char *filename, uint32_t flash_offset) {
    FIL file;
    UINT bytes_read;
    FRESULT res = f_open(&file, filename, FA_READ);
    
    if (res != FR_OK) {
        LOG_ERROR(TAG, "Failed to open file: %s (Error: %d)", filename, res);
        return false;
    }

    // 1. Read RELO header
    char magic[4];
    res = f_read(&file, magic, 4, &bytes_read);
    if (res != FR_OK || bytes_read != 4 || memcmp(magic, "RELO", 4) != 0) {
        LOG_ERROR(TAG, "Invalid file format (missing RELO)");
        f_close(&file);
        return false;
    }

    uint32_t num_relocs;
    res = f_read(&file, &num_relocs, 4, &bytes_read);
    if (res != FR_OK || bytes_read != 4 || num_relocs > MAX_INSTALL_RELOCS ||
        f_size(&file) < 8u + sizeof(blit_game_header_t) ||
        num_relocs > (f_size(&file) - 8u - sizeof(blit_game_header_t)) / 4u) {
        LOG_ERROR(TAG, "Invalid or excessive relocation count");
        f_close(&file);
        return false;
    }
    
    LOG_INFO(TAG, "Relocations: %lu", num_relocs);

    // 2. Read all relocation offsets
    uint32_t *relocations = (uint32_t *)malloc(num_relocs * sizeof(uint32_t));
    if (!relocations && num_relocs > 0) {
        LOG_ERROR(TAG, "Failed to allocate memory for %lu relocations", num_relocs);
        f_close(&file);
        return false;
    }

    for (uint32_t i = 0; i < num_relocs; i++) {
        uint32_t raw_offset;
        res = f_read(&file, &raw_offset, 4, &bytes_read);
        if (res != FR_OK || bytes_read != 4) {
            free(relocations);
            f_close(&file);
            return false;
        }
        // The file stores absolute memory addresses (0x90000000 + offset)
        // We want offsets relative to the start of the app in flash.
        relocations[i] = raw_offset - QSPI_FLASH_ADDRESS;
    }

    // Record the start of the binary payload
    uint32_t payload_start = f_tell(&file);

    // 3. Read BlitGameHeader to get the app size
    blit_game_header_t header;
    res = f_read(&file, &header, sizeof(header), &bytes_read);
    
    if (res != FR_OK || bytes_read != sizeof(header) || header.magic != BLIT_GAME_MAGIC) {
        LOG_ERROR(TAG, "Invalid game magic in header");
        free(relocations);
        f_close(&file);
        return false;
    }

    uint32_t app_size = header.end - QSPI_FLASH_ADDRESS;
    LOG_INFO(TAG, "App size: %lu bytes", app_size);

    // Safety check: QSPI is only 32MB
    if (app_size == 0 || app_size > 32 * 1024 * 1024) {
        LOG_ERROR(TAG, "Invalid app size! (Possible header corruption)");
        free(relocations);
        f_close(&file);
        return false;
    }

    /* NOTE (b46 reverted): an install-skip (compare the SD payload against
     * the mapped flash, skip the erase+write when identical) was added
     * here, but it toggled the QSPI out of command mode and back via
     * qspi_enable/disable_memorymapped_mode() — and disable does a full
     * RCC force-reset + re-init. That left the flash in a state where the
     * FOLLOWING launch from flash read garbage and the device rebooted
     * (HW: pop loaded twice — the two installs — then the third launch
     * (the skip path) failed and it wouldn't load again). Reverted to the
     * proven always-install; the ~1.4 s install is acceptable. Revisit
     * with a command-mode read (no mode toggling) if wanted later. */

    /* Allocate the bounded copy buffer before destructive flash operations. */
    uint8_t *buffer = (uint8_t *)malloc(INSTALL_BUFFER_SIZE);
    if (!buffer) {
        free(relocations);
        f_close(&file);
        return false;
    }

    // 4. Erase QSPI sectors
    LOG_INFO(TAG, "Erasing flash at 0x%08lX...", flash_offset);
    for (uint32_t offset = 0; offset < app_size; offset += QSPI_FLASH_SECTOR_SIZE) {
        qspi_sector_erase(flash_offset + offset);
    }

    // 5. Copy and Patch
    // Rewind to the start of the actual app data (which includes the header we just read)
    f_lseek(&file, payload_start);

    uint32_t bytes_processed = 0;
    size_t cur_reloc_idx = 0;
    bool success = true;

    LOG_INFO(TAG, "Flashing...");
    while (bytes_processed < app_size) {
        uint32_t to_read = app_size - bytes_processed;
        if (to_read > INSTALL_BUFFER_SIZE) to_read = INSTALL_BUFFER_SIZE;

        res = f_read(&file, buffer, to_read, &bytes_read);
        if (res != FR_OK || bytes_read == 0) {
            LOG_ERROR(TAG, "Read error from SD card at %lu", bytes_processed);
            success = false;
            break;
        }

        // Apply relocations to this chunk
        apply_relocs(bytes_processed, flash_offset, buffer, bytes_read, relocations, num_relocs, &cur_reloc_idx);

        // Write to QSPI
        if (qspi_write_buffer(flash_offset + bytes_processed, buffer, bytes_read) != HAL_OK) {
            LOG_ERROR(TAG, "Write error to QSPI at %lu", flash_offset + bytes_processed);
            success = false;
            break;
        }

        bytes_processed += bytes_read;
    }

    LOG_INFO(TAG, "Installation %s", success ? "Complete" : "Failed");

    free(buffer);
    free(relocations);
    f_close(&file);

    return success;
}
