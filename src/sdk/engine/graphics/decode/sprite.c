#include "sprite.h"
#include <string.h>

static uint16_t u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

bool blit_sprite_parse(const uint8_t *data, size_t length, blit_sprite_view_t *view) {
    if (!data || !view || length < 18 || memcmp(data, "SPRITE", 6)) return false;
    blit_sprite_view_t v = {0};
    if (!memcmp(data + 6, "RW", 2)) v.encoding = 0;
    else if (!memcmp(data + 6, "PK", 2)) v.encoding = 1;
    else if (!memcmp(data + 6, "RL", 2)) v.encoding = 2;
    else return false;
    v.total_size = u32(data + 8);
    if (v.total_size < 18 || v.total_size > length || data[16] != 2) return false;
    v.width = u16(data + 12); v.height = u16(data + 14);
    if (!v.width || !v.height || v.width > 32767 || v.height > 32767) return false;
    v.pixel_count = (uint32_t)v.width * v.height;
    v.palette_count = data[17] ? data[17] : 256;
    uint32_t prefix = 18 + 4u * v.palette_count;
    if (prefix > v.total_size) return false;
    v.palette = data + 18; v.pixels = data + prefix;
    v.encoded_size = v.total_size - prefix;
    v.bits = 1;
    while ((1u << v.bits) < v.palette_count) ++v.bits;
    if (v.encoding == 0 && v.encoded_size != v.pixel_count) return false;
    *view = v;
    return true;
}

typedef struct { const uint8_t *data; size_t length, byte; uint8_t bit; } reader_t;
static bool read_bits(reader_t *r, unsigned count, uint32_t *value) {
    *value = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (r->byte >= r->length) return false;
        *value = (*value << 1) | ((r->data[r->byte] >> (7 - r->bit)) & 1u);
        if (++r->bit == 8) { r->bit = 0; ++r->byte; }
    }
    return true;
}

bool blit_sprite_decode(const blit_sprite_view_t *v, uint8_t *output, size_t capacity) {
    if (!v || (output && capacity < v->pixel_count)) return false;
    if (v->encoding == 0) {
        for (uint32_t i = 0; i < v->pixel_count; ++i) {
            if (v->pixels[i] >= v->palette_count) return false;
            if (output) output[i] = v->pixels[i];
        }
        return true;
    }
    reader_t r = {v->pixels, v->encoded_size, 0, 0};
    uint32_t produced = 0;
    while (produced < v->pixel_count) {
        uint32_t run = 1, value, flag;
        if (v->encoding == 2) {
            if (!read_bits(&r, 1, &flag)) return false;
            if (flag) { if (!read_bits(&r, 8, &run)) return false; ++run; }
        }
        if (run > v->pixel_count - produced || !read_bits(&r, v->bits, &value) || value >= v->palette_count) return false;
        if (output) memset(output + produced, value, run);
        produced += run;
    }
    /* Only the final byte may contain zero padding; extra bytes are invalid. */
    if (r.byte < r.length) {
        if (!r.bit || r.byte + 1 != r.length) return false;
        uint32_t padding;
        if (!read_bits(&r, 8 - r.bit, &padding) || padding) return false;
    }
    return true;
}
