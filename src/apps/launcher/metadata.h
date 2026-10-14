#ifndef BLIT_METADATA_H
#define BLIT_METADATA_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/graphics/surface.h"

#define BLIT_META_MAGIC 0x4154454D54494C42LL // "BLITMETA" (little endian?) 
// Actually "BLITMETA" is 8 bytes.
// 'B' 'L' 'I' 'T' 'M' 'E' 'T' 'A'
// 0x42 0x4C 0x49 0x54 0x4D 0x45 0x54 0x41

typedef struct {
    char title[26];
    char author[18];
    char version[18];
    char description[130];
    char category[18];
    char url[130];
    uint32_t date;
    
    // Icon and splash image data (SPRITE format)
    uint8_t *icon_data;
    uint32_t icon_size;
    uint8_t *splash_data;
    uint32_t splash_size;
} blit_metadata_t;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint8_t format;
    uint16_t palette_count;
    const uint8_t *palette;
    const uint8_t *pixels;
    char type[3]; // "PK", "RL", "RW"
} blit_meta_image_t;

/**
 * @brief Parse metadata from a .blit file buffer
 * @param buffer Pointer to the start of the .blit file
 * @param size Size of the buffer
 * @param metadata Output metadata structure
 * @return true if metadata was found and parsed
 */
bool blit_metadata_parse(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata);
/* Metadata begins at buffer[0]; text is read from a bounded prefix. Images
 * extending past the prefix are omitted. All returned image bytes are borrowed. */
bool blit_metadata_parse_prefix(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata);

#endif // BLIT_METADATA_H
