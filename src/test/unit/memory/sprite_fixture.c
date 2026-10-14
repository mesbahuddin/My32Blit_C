#include "engine/graphics/surface.h"
#include <stdlib.h>
#include "metadata.h"

uint8_t sprite_input[4096];
uint8_t sprite_arena[4096];
uint32_t sprite_fail_alloc, sprite_free_count;
blit_surface_t sprite_surface;
blit_metadata_t sprite_metadata;
uint8_t sprite_rgba[4096];

void *malloc(size_t length) {
    return sprite_fail_alloc || length > sizeof(sprite_arena) ? NULL : sprite_arena;
}
void free(void *pointer) { if (pointer == sprite_arena) ++sprite_free_count; }
void *memset(void *pointer, int value, size_t count) {
    uint8_t *p = pointer;
    while (count--) *p++ = (uint8_t)value;
    return pointer;
}
void *memcpy(void *dest, const void *src, size_t count) {
    uint8_t *d = dest; const uint8_t *s = src;
    while (count--) *d++ = *s++;
    return dest;
}
int memcmp(const void *left, const void *right, size_t count) {
    const uint8_t *l = left, *r = right;
    while (count--) { if (*l != *r) return *l - *r; ++l; ++r; }
    return 0;
}
uint32_t sprite_test_load(uint32_t length) { return blit_surface_load_sized(&sprite_surface, sprite_input, length); }
uint32_t sprite_test_pixel(uint32_t index) { return sprite_surface.data[index]; }
uint32_t sprite_test_owned(void) { return sprite_surface.owned_data != NULL; }
uint32_t sprite_test_unload(void) { blit_surface_unload(&sprite_surface); return sprite_free_count; }
uint32_t sprite_test_blit(void) {
    blit_surface_t dest;
    memset(sprite_rgba, 0, sizeof(sprite_rgba));
    for (unsigned i = 3; i < sizeof(sprite_rgba); i += 4) sprite_rgba[i] = 255;
    blit_surface_init(&dest, sprite_rgba, BLIT_FORMAT_RGBA, sprite_surface.bounds);
    blit_surface_blit(&dest, &sprite_surface, sprite_surface.clip, blit_point_init(0, 0), 0);
    return 1;
}
uint32_t sprite_test_palette_blit(void) {
    blit_surface_t dest;
    memset(sprite_rgba, 9, sizeof(sprite_rgba));
    blit_surface_init(&dest, sprite_rgba, BLIT_FORMAT_P, sprite_surface.bounds);
    blit_surface_blit(&dest, &sprite_surface, sprite_surface.clip, blit_point_init(0, 0), 0);
    return 1;
}
uint32_t metadata_test_load(uint32_t length) { return blit_metadata_parse(sprite_input, length, &sprite_metadata); }
uint32_t metadata_test_prefix(uint32_t length) { return blit_metadata_parse_prefix(sprite_input, length, &sprite_metadata); }
uint32_t metadata_test_icon_size(void) { return sprite_metadata.icon_size; }
uint32_t metadata_test_splash_size(void) { return sprite_metadata.splash_size; }
