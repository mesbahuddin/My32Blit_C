#include "flash_installer.h"
#include "flash_storage.h"
#include "flash_status.h"
#include "engine/crc32.h"
#include "ff.h"
#include "blit_executable.h"
#include "core/quadspi.h"
#include "bsp.h"
#include "logger/logger.h"
#include <string.h>
#include <stdlib.h>

#define INSTALL_BUFFER_SIZE 4096u
#define RELOCATION_WINDOW 64u
#define MAX_INSTALL_RELOCS 65536u
#define APP_PARTITION_SIZE BLIT_APP_PARTITION_SIZE
#define TAG "INSTALLER"

typedef struct {
    FIL *file;
    uint32_t remaining, index, available, crc;
    uint32_t offsets[RELOCATION_WINDOW];
} relocation_reader_t;

static bool exact_read(FIL *file, void *data, UINT length) {
    UINT received;
    bool ok = f_read(file, data, length, &received) == FR_OK && received == length;
    if (!ok) flash_status_fail(FLASH_ERROR_READ);
    return ok;
}
static bool seek_to(FIL *file, uint32_t position) {
    bool ok = f_lseek(file, position) == FR_OK;
    if (!ok) flash_status_fail(FLASH_ERROR_READ);
    return ok;
}
static bool reset_reader(relocation_reader_t *reader, FIL *file, uint32_t count) {
    memset(reader, 0, sizeof(*reader));
    reader->file = file; reader->remaining = count; reader->crc = UINT32_MAX;
    return seek_to(file, 8);
}
static bool next_relocation(relocation_reader_t *reader, uint32_t *address) {
    if (!reader->remaining) return false;
    if (reader->index == reader->available) {
        uint32_t count = reader->remaining < RELOCATION_WINDOW ? reader->remaining : RELOCATION_WINDOW;
        if (!exact_read(reader->file, reader->offsets, count * 4u)) return false;
        reader->index = 0; reader->available = count;
    }
    *address = reader->offsets[reader->index++];
    reader->crc = blit_crc32_update(reader->crc, address, 4);
    --reader->remaining;
    return true;
}

static bool install_or_validate(const char *filename, uint32_t flash_offset, bool validate_only) {
    FIL file, table;
    bool table_open = false, success = false;
    uint8_t *buffer = NULL;
    flash_status_start(FLASH_OP_PACKAGE);
    if (!filename || !flash_storage_begin()) {
        flash_status_fail(FLASH_ERROR_CONTEXT); flash_status_finish(false); return false;
    }
    bool was_mapped = is_qspi_memorymapped();
    if (f_open(&file, filename, FA_READ) != FR_OK) {
        flash_status_fail(FLASH_ERROR_OPEN); flash_storage_end(); flash_status_finish(false); return false;
    }
#define INSTALL_FAIL(error) do { flash_status_fail(error); goto done; } while (0)
    uint8_t prefix[8];
    if (!exact_read(&file, prefix, sizeof(prefix)) || memcmp(prefix, "RELO", 4)) INSTALL_FAIL(FLASH_ERROR_FORMAT);
    uint32_t count;
    memcpy(&count, prefix + 4, 4);
    if (count > MAX_INSTALL_RELOCS || f_size(&file) < 8u + sizeof(blit_game_header_t) ||
        count > (f_size(&file) - 8u - sizeof(blit_game_header_t)) / 4u) INSTALL_FAIL(FLASH_ERROR_RELOCATION);
    uint32_t payload = 8u + count * 4u;
    blit_game_header_t header;
    if (!seek_to(&file, payload) || !exact_read(&file, &header, sizeof(header)) ||
        header.magic != BLIT_GAME_MAGIC || header.end < QSPI_FLASH_ADDRESS + sizeof(header)) INSTALL_FAIL(FLASH_ERROR_FORMAT);
    if (header.api_version_major != BLIT_API_VERSION_MAJOR) INSTALL_FAIL(FLASH_ERROR_API);
    uint32_t size = header.end - QSPI_FLASH_ADDRESS;
    if (size > f_size(&file) - payload || size > APP_PARTITION_SIZE ||
        flash_offset % QSPI_FLASH_SECTOR_SIZE || flash_offset > APP_PARTITION_SIZE - size) INSTALL_FAIL(FLASH_ERROR_BOUNDS);
    uintptr_t callbacks[] = {(uintptr_t)header.render, (uintptr_t)header.tick, (uintptr_t)header.init};
    for (unsigned i = 0; i < 3; ++i)
        if (!(callbacks[i] & 1u) || (callbacks[i] & ~1u) < QSPI_FLASH_ADDRESS ||
            (callbacks[i] & ~1u) >= header.end) INSTALL_FAIL(FLASH_ERROR_FORMAT);
    if (f_open(&table, filename, FA_READ) != FR_OK) INSTALL_FAIL(FLASH_ERROR_OPEN);
    table_open = true;
    relocation_reader_t reader;
    if (!reset_reader(&reader, &table, count)) INSTALL_FAIL(FLASH_ERROR_READ);
    uint32_t previous = 0, address, value, header_fields = 0;
    /* Preflight the complete table and pointed-to words before erasing. */
    flash_status_progress(FLASH_STAGE_RELOCATIONS, 0, count);
    for (uint32_t i = 0; i < count; ++i) {
        if (!next_relocation(&reader, &address) || address % 4u ||
            address < QSPI_FLASH_ADDRESS || address > header.end - 4u ||
            (i && address <= previous)) INSTALL_FAIL(FLASH_ERROR_RELOCATION);
        previous = address;
        if (!seek_to(&file, payload + address - QSPI_FLASH_ADDRESS) ||
            !exact_read(&file, &value, 4) || (value & ~1u) < QSPI_FLASH_ADDRESS ||
            (value & ~1u) > header.end) INSTALL_FAIL(FLASH_ERROR_RELOCATION);
        if (address >= QSPI_FLASH_ADDRESS + 4u && address <= QSPI_FLASH_ADDRESS + 16u)
            header_fields |= 1u << ((address - QSPI_FLASH_ADDRESS) / 4u - 1u);
        if ((i & 63u) == 0 || i + 1 == count) {
            bsp_watchdog_kick();
            flash_status_progress(FLASH_STAGE_RELOCATIONS, i + 1, count);
        }
    }
    if (flash_offset && header_fields != 15u) INSTALL_FAIL(FLASH_ERROR_RELOCATION);
    uint32_t table_crc = reader.crc;
    buffer = malloc(INSTALL_BUFFER_SIZE);
    if (!buffer) INSTALL_FAIL(FLASH_ERROR_MEMORY);
    /* Require the image CRC emitted by current tools. A legacy metadata-only
     * CRC cannot establish code integrity; rebuild such packages first. */
    uint8_t metadata[14];
    if (!seek_to(&file, payload + size) || !exact_read(&file, metadata, sizeof(metadata)) ||
        memcmp(metadata, "BLITMETA", 8)) INSTALL_FAIL(FLASH_ERROR_FORMAT);
    uint32_t metadata_size = metadata[8] | ((uint32_t)metadata[9] << 8);
    uint32_t expected_crc;
    memcpy(&expected_crc, metadata + 10, 4);
    if (metadata_size < 4 || 10u + metadata_size != f_size(&file) - payload - size ||
        !seek_to(&file, payload)) INSTALL_FAIL(FLASH_ERROR_FORMAT);
    uint32_t source_crc = UINT32_MAX;
    flash_status_progress(FLASH_STAGE_SOURCE, 0, size);
    for (uint32_t offset = 0; offset < size;) {
        UINT length = size - offset < INSTALL_BUFFER_SIZE ? size - offset : INSTALL_BUFFER_SIZE;
        if (!exact_read(&file, buffer, length)) INSTALL_FAIL(FLASH_ERROR_READ);
        source_crc = blit_crc32_update(source_crc, buffer, length);
        offset += length;
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_SOURCE, offset, size);
    }
    if (~source_crc != expected_crc) {
        LOG_INFO(TAG, "Image checksum mismatch; rebuild legacy or corrupt package");
        INSTALL_FAIL(FLASH_ERROR_CRC);
    }
    if (validate_only) { success = true; goto done; }
    if (!reset_reader(&reader, &table, count) || !seek_to(&file, payload)) INSTALL_FAIL(FLASH_ERROR_READ);
    bool have_relocation = count != 0;
    if (have_relocation && !next_relocation(&reader, &address)) INSTALL_FAIL(FLASH_ERROR_READ);
    LOG_INFO(TAG, "Installing %lu bytes with %lu streamed relocations at 0x%08lX", size, count, flash_offset);
    uint32_t erase_size = (size + QSPI_FLASH_SECTOR_SIZE - 1u) / QSPI_FLASH_SECTOR_SIZE * QSPI_FLASH_SECTOR_SIZE;
    flash_status_progress(FLASH_STAGE_ERASE, 0, erase_size);
    for (uint32_t offset = 0; offset < size; offset += QSPI_FLASH_SECTOR_SIZE) {
        flash_status_touch();
        if (qspi_sector_erase(flash_offset + offset) != HAL_OK) INSTALL_FAIL(FLASH_ERROR_ERASE);
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_ERASE, offset + QSPI_FLASH_SECTOR_SIZE, erase_size);
    }
    uint32_t processed = 0, applied = 0, installed_crc = UINT32_MAX;
    source_crc = UINT32_MAX;
    flash_status_progress(FLASH_STAGE_WRITE, 0, size);
    while (processed < size) {
#ifdef BLIT_STORAGE_SELF_TEST
        if (processed >= blit_storage_fail_copy_after) INSTALL_FAIL(FLASH_ERROR_READ);
#endif
        uint32_t length = size - processed;
        if (length > INSTALL_BUFFER_SIZE) length = INSTALL_BUFFER_SIZE;
        if (!exact_read(&file, buffer, length)) INSTALL_FAIL(FLASH_ERROR_READ);
        source_crc = blit_crc32_update(source_crc, buffer, length);
        while (have_relocation && address - QSPI_FLASH_ADDRESS < processed + length) {
            uint32_t position = address - QSPI_FLASH_ADDRESS - processed;
            if (address - QSPI_FLASH_ADDRESS < processed || position + 4u > length) INSTALL_FAIL(FLASH_ERROR_CHANGED);
            memcpy(&value, buffer + position, 4);
            value += flash_offset;
            memcpy(buffer + position, &value, 4);
            ++applied;
            have_relocation = applied < count;
            if (have_relocation && !next_relocation(&reader, &address)) INSTALL_FAIL(FLASH_ERROR_READ);
        }
        installed_crc = blit_crc32_update(installed_crc, buffer, length);
        /* The magic is a commit marker. Leave it erased until readback passes. */
        if (!processed) memset(buffer, 0xFF, 4);
        if (qspi_write_buffer(flash_offset + processed, buffer, length) != HAL_OK) INSTALL_FAIL(FLASH_ERROR_WRITE);
        processed += length;
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_WRITE, processed, size);
    }
    if (applied != count || reader.crc != table_crc || ~source_crc != expected_crc) INSTALL_FAIL(FLASH_ERROR_CHANGED);
    uint32_t readback_crc = UINT32_MAX;
    flash_status_progress(FLASH_STAGE_READBACK, 0, size);
    for (uint32_t offset = 0; offset < size;) {
        UINT length = size - offset < INSTALL_BUFFER_SIZE ? size - offset : INSTALL_BUFFER_SIZE;
        if (qspi_read_buffer(flash_offset + offset, buffer, length) != HAL_OK) INSTALL_FAIL(FLASH_ERROR_READBACK);
        if (!offset) {
            uint32_t erased; memcpy(&erased, buffer, 4);
            if (erased != UINT32_MAX) INSTALL_FAIL(FLASH_ERROR_READBACK);
            memcpy(buffer, &header.magic, 4);
        }
        readback_crc = blit_crc32_update(readback_crc, buffer, length);
        offset += length;
        bsp_watchdog_kick();
        flash_status_progress(FLASH_STAGE_READBACK, offset, size);
    }
    if (readback_crc != installed_crc) INSTALL_FAIL(FLASH_ERROR_READBACK);
    flash_status_progress(FLASH_STAGE_COMMIT, 0, 1);
    /* Close all source handles successfully before committing flash validity. */
    FRESULT table_result = f_close(&table);
    table_open = false;
    FRESULT file_result = f_close(&file);
    if (table_result != FR_OK || file_result != FR_OK) { flash_status_fail(FLASH_ERROR_CLOSE); goto closed; }
    if (qspi_write_buffer(flash_offset, (const uint8_t *)&header.magic, 4) != HAL_OK) {
        flash_status_fail(FLASH_ERROR_WRITE); goto closed;
    }
    if (qspi_read_buffer(flash_offset, buffer, 4) != HAL_OK || memcmp(buffer, &header.magic, 4)) {
        flash_status_fail(FLASH_ERROR_READBACK); goto closed;
    }
    success = true;
    goto closed;
done:
    if (table_open && f_close(&table) != FR_OK) { flash_status_fail(FLASH_ERROR_CLOSE); success = false; }
    if (f_close(&file) != FR_OK) { flash_status_fail(FLASH_ERROR_CLOSE); success = false; }
closed:
    free(buffer);
    if (was_mapped && !is_qspi_memorymapped() && qspi_enable_memorymapped_mode() != HAL_OK) {
        flash_status_fail(FLASH_ERROR_MAP); success = false;
    }
    flash_storage_end();
    flash_status_finish(success);
    LOG_INFO(TAG, "Installation %s", success ? "Complete" : "Failed");
    return success;
#undef INSTALL_FAIL
}

bool flash_validate_from_sd(const char *filename, uint32_t flash_offset) {
    return install_or_validate(filename, flash_offset, true);
}
bool flash_install_from_sd(const char *filename, uint32_t flash_offset) {
    return install_or_validate(filename, flash_offset, false);
}
