#ifndef BLIT_IMAGE_H
#define BLIT_IMAGE_H

#include "engine/graphics/surface.h"
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief  Loads an image (JPEG, PNG, etc) into a surface.
 * @param  s       Surface to initialize and fill.
 * @param  ptr     Pointer to the encoded image data.
 * @param  len     Length of the data.
 * @return true on success.
 */
bool blit_image_load_buffer(blit_surface_t *s, const uint8_t *ptr, uint32_t len);

/**
 * @brief  Loads an image from a file into a surface.
 * @param  s       Surface to initialize and fill.
 * @param  path    Path to the file.
 * @return true on success.
 */
bool blit_image_load_file(blit_surface_t *s, const char *path);

#endif // BLIT_IMAGE_H
