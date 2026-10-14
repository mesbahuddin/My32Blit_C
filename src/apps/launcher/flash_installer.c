#include "flash_installer.h"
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
#define APP_PARTITION_SIZE (8u * 1024u * 1024u)
#define TAG "INSTALLER"

typedef struct {
    FIL *file;
    uint32_t remaining, index, available;
    uint32_t offsets[RELOCATION_WINDOW];
} relocation_reader_t;

static bool exact_read(FIL *file, void *data, UINT length) {
    UINT received;
    return f_read(file, data, length, &received) == FR_OK && received == length;
}
static bool reset_reader(relocation_reader_t *reader, FIL *file, uint32_t count) {
    memset(reader, 0, sizeof(*reader));
    reader->file = file; reader->remaining = count;
    return f_lseek(file, 8) == FR_OK;
}
static bool next_relocation(relocation_reader_t *reader, uint32_t *address) {
    if (!reader->remaining) return false;
    if (reader->index == reader->available) {
        uint32_t count = reader->remaining < RELOCATION_WINDOW ? reader->remaining : RELOCATION_WINDOW;
        if (!exact_read(reader->file, reader->offsets, count * 4u)) return false;
        reader->index = 0; reader->available = count;
    }
    *address = reader->offsets[reader->index++];
    --reader->remaining;
    return true;
}

bool flash_install_from_sd(const char *filename, uint32_t flash_offset) {
    FIL file, table;
    bool table_open = false, success = false;
    uint8_t *buffer = NULL;
    if (f_open(&file, filename, FA_READ) != FR_OK) return false;
    uint8_t prefix[8];
    if (!exact_read(&file, prefix, sizeof(prefix)) || memcmp(prefix, "RELO", 4)) goto done;
    uint32_t count;
    memcpy(&count, prefix + 4, 4);
    if (count > MAX_INSTALL_RELOCS || f_size(&file) < 8u + sizeof(blit_game_header_t) ||
        count > (f_size(&file) - 8u - sizeof(blit_game_header_t)) / 4u) goto done;
    uint32_t payload = 8u + count * 4u;
    blit_game_header_t header;
    if (f_lseek(&file, payload) != FR_OK || !exact_read(&file, &header, sizeof(header)) ||
        header.magic != BLIT_GAME_MAGIC || header.end < QSPI_FLASH_ADDRESS + sizeof(header) ||
        header.api_version_major != BLIT_API_VERSION_MAJOR) goto done;
    uint32_t size = header.end - QSPI_FLASH_ADDRESS;
    if (size > f_size(&file) - payload || size > APP_PARTITION_SIZE ||
        flash_offset % QSPI_FLASH_SECTOR_SIZE || flash_offset > APP_PARTITION_SIZE - size) goto done;
    uintptr_t callbacks[] = {(uintptr_t)header.render, (uintptr_t)header.tick, (uintptr_t)header.init};
    for (unsigned i = 0; i < 3; ++i)
        if (!(callbacks[i] & 1u) || (callbacks[i] & ~1u) < QSPI_FLASH_ADDRESS ||
            (callbacks[i] & ~1u) >= header.end) goto done;
    if (f_open(&table, filename, FA_READ) != FR_OK) goto done;
    table_open = true;
    relocation_reader_t reader;
    if (!reset_reader(&reader, &table, count)) goto done;
    uint32_t previous = 0, address, value, header_fields = 0;
    /* Preflight the complete table and pointed-to words before erasing. */
    for (uint32_t i = 0; i < count; ++i) {
        if (!next_relocation(&reader, &address) || address % 4u ||
            address < QSPI_FLASH_ADDRESS || address > header.end - 4u ||
            (i && address <= previous)) goto done;
        previous = address;
        if (f_lseek(&file, payload + address - QSPI_FLASH_ADDRESS) != FR_OK ||
            !exact_read(&file, &value, 4) || (value & ~1u) < QSPI_FLASH_ADDRESS ||
            (value & ~1u) > header.end) goto done;
        if (address >= QSPI_FLASH_ADDRESS + 4u && address <= QSPI_FLASH_ADDRESS + 16u)
            header_fields |= 1u << ((address - QSPI_FLASH_ADDRESS) / 4u - 1u);
        if ((i & 63u) == 0) bsp_watchdog_kick();
    }
    if (flash_offset && header_fields != 15u) goto done;
    buffer = malloc(INSTALL_BUFFER_SIZE);
    if (!buffer || !reset_reader(&reader, &table, count) || f_lseek(&file, payload) != FR_OK) goto done;
    bool have_relocation = count != 0;
    if (have_relocation && !next_relocation(&reader, &address)) goto done;
    LOG_INFO(TAG, "Installing %lu bytes with %lu streamed relocations at 0x%08lX", size, count, flash_offset);
    for (uint32_t offset = 0; offset < size; offset += QSPI_FLASH_SECTOR_SIZE) {
        if (qspi_sector_erase(flash_offset + offset) != HAL_OK) goto done;
        bsp_watchdog_kick();
    }
    uint32_t processed = 0, applied = 0;
    while (processed < size) {
        uint32_t length = size - processed;
        if (length > INSTALL_BUFFER_SIZE) length = INSTALL_BUFFER_SIZE;
        if (!exact_read(&file, buffer, length)) goto done;
        while (have_relocation && address - QSPI_FLASH_ADDRESS < processed + length) {
            uint32_t position = address - QSPI_FLASH_ADDRESS - processed;
            if (address - QSPI_FLASH_ADDRESS < processed || position + 4u > length) goto done;
            memcpy(&value, buffer + position, 4);
            value += flash_offset;
            memcpy(buffer + position, &value, 4);
            ++applied;
            have_relocation = applied < count;
            if (have_relocation && !next_relocation(&reader, &address)) goto done;
        }
        if (qspi_write_buffer(flash_offset + processed, buffer, length) != HAL_OK) goto done;
        processed += length;
        bsp_watchdog_kick();
    }
    success = applied == count;
done:
    free(buffer);
    if (table_open && f_close(&table) != FR_OK) success = false;
    if (f_close(&file) != FR_OK) success = false;
    LOG_INFO(TAG, "Installation %s", success ? "Complete" : "Failed");
    return success;
}
