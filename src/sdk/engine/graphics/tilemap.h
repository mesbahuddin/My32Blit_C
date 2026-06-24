/**
 * @file    tilemap.h
 * @brief   2D Tilemap system for 32Blit.
 * @details Implements a grid-based tile renderer with support for:
 *          - TMX asset loading.
 *          - Infinite repeating/clamping modes.
 *          - Affine transformations (rotation/scale) per scanline.
 *          - Per-tile transformations (flip/rotate).
 */

#ifndef BLIT_TILEMAP_H
#define BLIT_TILEMAP_H

#include "engine/graphics/surface.h"
#include "engine/types/point.h"
#include "engine/types/size.h"
#include "engine/types/mat3.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief TMX binary header flags */
typedef enum {
    BLIT_TMX_16BIT      = (1 << 0), ///< Tile data is 16-bit
    BLIT_TMX_TRANSFORMS = (1 << 1)  ///< Transform data is included
} blit_tmx_flags_t;

/** @brief TMX binary structure (MTMX) */
#pragma pack(push, 1)
typedef struct {
    char head[4];           ///< "MTMX"
    uint16_t header_len;    ///< Size of this header
    uint16_t flags;         ///< TMX flags
    uint16_t empty_tile;    ///< ID of the transparent tile
    uint16_t width;         ///< Map width in tiles
    uint16_t height;        ///< Map height in tiles
    uint16_t layers;        ///< Number of layers
    uint8_t data[];         ///< Flexible array of tile data
} blit_tmx_t;
#pragma pack(pop)

/** @brief Tilemap repeating behavior */
typedef enum {
    BLIT_TILEMAP_NONE = 0,          ///< Draw nothing outside bounds
    BLIT_TILEMAP_REPEAT = 1,        ///< Infinite wrap-around
    BLIT_TILEMAP_DEFAULT_FILL = 2,  ///< Fill with default_tile_id
    BLIT_TILEMAP_CLAMP_TO_EDGE = 3  ///< Repeat edge tiles
} blit_tilemap_repeat_t;

/** @brief Core Tilemap structure */
typedef struct {
    blit_size_t bounds;             ///< Dimensions in tiles (should be power-of-two)
    void *tiles;                    ///< Array of tile IDs (uint8_t or uint16_t)
    uint8_t *transforms;            ///< Optional array of per-tile transforms
    blit_surface_t *sprites;        ///< Spritesheet surface
    blit_mat3_t transform;          ///< Global affine transform
    
    blit_tilemap_repeat_t repeat;   ///< How to handle out-of-bounds
    uint16_t default_tile_id;       ///< Tile to use for DEFAULT_FILL
    int16_t empty_tile_id;          ///< Tile ID that should be transparent (-1 for none)
    bool is_16bit;                  /**< Whether tiles are uint16_t */
    uint8_t *tile_flags;            /**< Optional per-tile uint8_t flags (collision, etc.) */
} blit_tilemap_t;

/**
 * @brief  Initialize a tilemap structure.
 */
void blit_tilemap_init(blit_tilemap_t *tm, void *tiles, uint8_t *transforms, blit_size_t bounds, blit_surface_t *sprites);

/**
 * @brief  Load a tilemap from a TMX binary asset.
 * @param  asset  Pointer to raw MTMX data.
 * @param  layer  Layer index to load.
 * @return Pointer to a newly allocated tilemap (must be freed by caller).
 */
blit_tilemap_t* blit_tilemap_load_tmx(const uint8_t *asset, blit_surface_t *sprites, int layer);

/** @brief Scanline callback type for perspective effects */
typedef blit_mat3_t (*blit_tilemap_scanline_cb)(uint8_t y, void *user_data);

/**
 * @brief  Draw a tilemap viewport with optional scanline transformations.
 */
void blit_tilemap_draw(blit_tilemap_t *tm, blit_surface_t *dest, blit_rect_t view, blit_tilemap_scanline_cb cb, void *user_data);

/**
 * @brief  Internal texture span rendering used by mode7 and tilemap drawing.
 */
void blit_tilemap_texture_span(blit_tilemap_t *tm, blit_surface_t *dest, blit_point_t s, uint32_t c, blit_vec2_t swc, blit_vec2_t ewc);

/** @brief Get per-tile flags at (x,y). Returns 0 if no flags array. */
uint8_t blit_tilemap_get_flags(const blit_tilemap_t *tm, int x, int y);
/** @brief Set per-tile flags at (x,y). No-op if no flags array. */
void blit_tilemap_set_flags(blit_tilemap_t *tm, int x, int y, uint8_t v);

#ifdef __cplusplus
}
#endif

#endif // BLIT_TILEMAP_H
