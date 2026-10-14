#include "metadata.h"
#include "engine/graphics/decode/sprite.h"
#include <string.h>

static uint16_t u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void text(char *dest, const uint8_t **source, size_t length) {
    memcpy(dest, *source, length); dest[length] = '\0'; *source += length;
}

static bool parse(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata, bool prefix_only) {
    if (!buffer || !metadata || size < 10) return false;
    const uint8_t *payload = NULL, *end = NULL;
    /* Fixed fields through the file-type count occupy 363 payload bytes. */
    for (size_t i = size - 10 + 1; i-- > 0;) {
        if (prefix_only && i) continue;
        if (memcmp(buffer + i, "BLITMETA", 8)) continue;
        uint16_t length = u16(buffer + i + 8);
        if (length < 363 || size - i - 10 < 363 || (!prefix_only && length > size - i - 10)) continue;
        if (memcmp(buffer + i + 10 + 208, "BLITTYPE", 8)) continue;
        payload = buffer + i + 10;
        end = length > size - i - 10 ? buffer + size : payload + length;
        break;
    }
    if (!payload) return false;
    blit_metadata_t parsed = {0};
    const uint8_t *p = payload + 20;
    text(parsed.title, &p, 25); text(parsed.description, &p, 129);
    text(parsed.version, &p, 17); text(parsed.author, &p, 17);
    p += 8;
    text(parsed.category, &p, 17); text(parsed.url, &p, 129);
    unsigned filetypes = *p++;
    if ((size_t)(end - p) < filetypes * 5u) return false;
    p += filetypes * 5u;
    for (unsigned image = 0; image < 2; ++image) {
        if (end - p < 12 || memcmp(p, "SPRITE", 6)) break;
        uint32_t length = u32(p + 8);
        if (length < 18 || length > (size_t)(end - p)) break;
        blit_sprite_view_t view;
        if (blit_sprite_parse(p, length, &view) && blit_sprite_decode(&view, NULL, 0)) {
            if (!image) { parsed.icon_data = (uint8_t *)p; parsed.icon_size = length; }
            else { parsed.splash_data = (uint8_t *)p; parsed.splash_size = length; }
        }
        /* Legacy invalid images are omitted while their text remains readable. */
        p += length;
    }
    *metadata = parsed;
    return true;
}
bool blit_metadata_parse(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata) {
    return parse(buffer, size, metadata, false);
}
bool blit_metadata_parse_prefix(const uint8_t *buffer, uint32_t size, blit_metadata_t *metadata) {
    return parse(buffer, size, metadata, true);
}
