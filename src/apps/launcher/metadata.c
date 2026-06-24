#include "metadata.h"
#include "logger/logger.h"
#include <string.h>

#define TAG "METADATA"

static const char *META_MAGIC = "BLITMETA";

bool blit_metadata_parse(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata) {
    if (!buffer || size < 8) return false;

    // Scan from the end for BLITMETA
    const uint8_t *ptr = NULL;
    for (int i = (int)size - 8; i >= 0; i--) {
        if (memcmp(&buffer[i], META_MAGIC, 8) == 0) {
            ptr = &buffer[i + 8];
            break;
        }
    }

    if (!ptr) {
        LOG_DEBUG(TAG, "No BLITMETA header found");
        return false;
    }

    // Skip data length (2), checksum (4), and date (16)
    ptr += 2 + 4 + 16;

    // Title (25 bytes)
    memcpy(metadata->title, ptr, 25);
    metadata->title[25] = '\0';
    ptr += 25;

    // Description (129 bytes)
    memcpy(metadata->description, ptr, 129);
    metadata->description[129] = '\0';
    ptr += 129;

    // Version (17 bytes)
    memcpy(metadata->version, ptr, 17);
    metadata->version[17] = '\0';
    ptr += 17;

    // Author (17 bytes)
    memcpy(metadata->author, ptr, 17);
    metadata->author[17] = '\0';
    ptr += 17;

    // BLITTYPE magic (8 bytes)
    if (memcmp(ptr, "BLITTYPE", 8) == 0) {
        ptr += 8;
    }

    // Category (17 bytes)
    memcpy(metadata->category, ptr, 17);
    metadata->category[17] = '\0';
    ptr += 17;

    // URL (129 bytes)
    memcpy(metadata->url, ptr, 129);
    metadata->url[129] = '\0';
    ptr += 129;

    // Parse icon SPRITE data (if present)
    if (ptr + 12 <= buffer + size && memcmp(ptr, "SPRITE", 6) == 0) {
        uint32_t icon_size = *(uint32_t*)(ptr + 8);
        if (ptr + 12 + icon_size <= buffer + size) {
            metadata->icon_data = (uint8_t*)ptr;
            metadata->icon_size = 12 + icon_size;
            ptr += 12 + icon_size;
        }
    }

    // Parse splash SPRITE data (if present)
    if (ptr + 12 <= buffer + size && memcmp(ptr, "SPRITE", 6) == 0) {
        uint32_t splash_size = *(uint32_t*)(ptr + 8);
        if (ptr + 12 + splash_size <= buffer + size) {
            metadata->splash_data = (uint8_t*)ptr;
            metadata->splash_size = 12 + splash_size;
        }
    }

    LOG_INFO(TAG, "Parsed Metadata: %s by %s", metadata->title, metadata->author);
    return true;
}
