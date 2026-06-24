#include "tilemap.h"
#include <stdlib.h>
#include <string.h>

void blit_tilemap_init(blit_tilemap_t *tm, void *tiles, uint8_t *transforms, blit_size_t bounds, blit_surface_t *sprites) {
    tm->bounds = bounds;
    tm->tiles = tiles;
    tm->transforms = transforms;
    tm->sprites = sprites;
    tm->transform = blit_mat3_identity();
    tm->repeat = BLIT_TILEMAP_NONE;
    tm->default_tile_id = 0;
    tm->empty_tile_id = -1;
    tm->is_16bit = false;
}

blit_tilemap_t* blit_tilemap_load_tmx(const uint8_t *asset, blit_surface_t *sprites, int layer) {
    const blit_tmx_t *map = (const blit_tmx_t *)asset;

    if (memcmp(map->head, "MTMX", 4) != 0) {
        return NULL;
    }

    bool is_16bit = (map->flags & BLIT_TMX_16BIT) != 0;
    uint32_t layer_size = map->width * map->height;
    uint32_t tile_stride = is_16bit ? 2 : 1;

    void *tile_data = malloc(layer_size * tile_stride);
    if (!tile_data) return NULL;
    memcpy(tile_data, map->data + (layer_size * tile_stride) * layer, layer_size * tile_stride);

    uint8_t *transform_data = NULL;
    if (map->flags & BLIT_TMX_TRANSFORMS) {
        // Transforms are always 8-bit, stored after all tile layers
        const uint8_t *transform_base = map->data + (layer_size * tile_stride) * map->layers;
        transform_data = malloc(layer_size);
        if (transform_data) {
            memcpy(transform_data, transform_base + layer_size * layer, layer_size);
        }
    }

    blit_tilemap_t *tm = malloc(sizeof(blit_tilemap_t));
    if (!tm) {
        free(tile_data);
        if (transform_data) free(transform_data);
        return NULL;
    }

    blit_tilemap_init(tm, tile_data, transform_data, blit_size_init(map->width, map->height), sprites);
    tm->empty_tile_id = map->empty_tile;
    tm->is_16bit = is_16bit;

    return tm;
}

static int32_t tilemap_offset(blit_tilemap_t *tm, int16_t x, int16_t y) {
    int32_t cx = ((uint32_t)x) & (tm->bounds.w - 1);
    int32_t cy = ((uint32_t)y) & (tm->bounds.h - 1);

    if ((x ^ cx) | (y ^ cy)) {
        if (tm->repeat == BLIT_TILEMAP_DEFAULT_FILL)
            return tm->default_tile_id; // matches reference: return tile_id as array index

        if (tm->repeat == BLIT_TILEMAP_REPEAT)
            return cx + cy * tm->bounds.w;

        if (tm->repeat == BLIT_TILEMAP_CLAMP_TO_EDGE) {
            if (x != cx) cx = x < 0 ? 0 : tm->bounds.w - 1;
            if (y != cy) cy = y < 0 ? 0 : tm->bounds.h - 1;
            return cx + cy * tm->bounds.w;
        }

        return -1;
    }

    return cx + cy * tm->bounds.w;
}

void blit_tilemap_texture_span(blit_tilemap_t *tm, blit_surface_t *dest, blit_point_t s, uint32_t c, blit_vec2_t swc, blit_vec2_t ewc) {
    blit_surface_t *src = tm->sprites;
    const int fix_shift = 16;

    blit_point_t wc = blit_point_init((int32_t)(swc.x * (1 << fix_shift)), (int32_t)(swc.y * (1 << fix_shift)));
    blit_vec2_t dwc_vec = blit_vec2_init((ewc.x - swc.x) / (float)c, (ewc.y - swc.y) / (float)c);
    blit_point_t dwc = blit_point_init((int32_t)(dwc_vec.x * (1 << fix_shift)), (int32_t)(dwc_vec.y * (1 << fix_shift)));

    int32_t doff = s.x + s.y * dest->bounds.w;

    do {
        int16_t wcx = wc.x >> fix_shift;
        int16_t wcy = wc.y >> fix_shift;

        int32_t toff = tilemap_offset(tm, wcx >> 3, wcy >> 3);

        if (toff != -1 && ((uint8_t*)tm->tiles)[toff] != (uint8_t)tm->empty_tile_id) {
            uint8_t tile_id = ((uint8_t*)tm->tiles)[toff];
            uint8_t transform = (tm->transforms && toff >= 0) ? tm->transforms[toff] : 0;

            int u = wcx & 0x7;
            int v = wcy & 0x7;

            if (transform) {
                v = (transform & 0x02) ? (7 - v) : v;
                u = (transform & 0x04) ? (7 - u) : u;
                if (transform & 0x01) { int tmp = u; u = v; v = tmp; }
            }

            u += (tile_id & 0x0F) * 8;
            v += (tile_id >> 4) * 8;

            int count = 0;
            do {
                wc.x += dwc.x;
                wc.y += dwc.y;
                c--;
                count++;
            } while (c && (wc.x >> fix_shift) == wcx && (wc.y >> fix_shift) == wcy);

            blit_pen_t pen = src->pgf(src, blit_surface_offset(src, u, v));
            dest->pbf(&pen, dest, doff, count);

            doff += count;
            continue;
        }

        do {
            wc.x += dwc.x;
            wc.y += dwc.y;
            doff++;
            c--;
        } while (c && (wc.x >> (fix_shift + 3)) == (wcx >> 3) && (wc.y >> (fix_shift + 3)) == (wcy >> 3));

    } while (c);
}

void blit_tilemap_draw(blit_tilemap_t *tm, blit_surface_t *dest, blit_rect_t view, blit_tilemap_scanline_cb cb, void *user_data) {
    view = blit_rect_intersection(&dest->clip, &view);
    for (uint16_t y = view.y; y < view.y + view.h; y++) {
        blit_vec2_t swc = blit_vec2_init(view.x, y);
        blit_vec2_t ewc = blit_vec2_init(view.x + view.w, y);
        if (cb) {
            blit_mat3_t custom_transform = cb(y, user_data);
            blit_vec2_transform(&swc, &custom_transform);
            blit_vec2_transform(&ewc, &custom_transform);
        } else {
            blit_vec2_transform(&swc, &tm->transform);
            blit_vec2_transform(&ewc, &tm->transform);
        }
        blit_tilemap_texture_span(tm, dest, blit_point_init(view.x, y), view.w, swc, ewc);
    }
}

uint8_t blit_tilemap_get_flags(const blit_tilemap_t *tm, int x, int y) {
    if (!tm->tile_flags) return 0;
    if (x < 0 || y < 0 || x >= tm->bounds.w || y >= tm->bounds.h) return 0;
    return tm->tile_flags[y * tm->bounds.w + x];
}

void blit_tilemap_set_flags(blit_tilemap_t *tm, int x, int y, uint8_t v) {
    if (!tm->tile_flags) return;
    if (x < 0 || y < 0 || x >= tm->bounds.w || y >= tm->bounds.h) return;
    tm->tile_flags[y * tm->bounds.w + x] = v;
}
