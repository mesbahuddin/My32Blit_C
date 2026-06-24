/*
 * jpeg_hw.h
 *
 * Hardware-accelerated JPEG decoding for STM32H7.
 */

#ifndef JPEG_HW_H
#define JPEG_HW_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/graphics/surface.h"

/**
 * @brief Initialize the JPEG hardware peripheral and color tables.
 */
void blit_jpeg_init(void);

/**
 * @brief Decode a JPEG from a memory buffer.
 * @param ptr Pointer to the JPEG data
 * @param len Length of the JPEG data
 * @param out_surface Surface to store the decoded image (must be pre-allocated or will be allocated)
 * @return true if decoding was successful
 */
bool blit_jpeg_decode_buffer(const uint8_t *ptr, uint32_t len, blit_surface_t *out_surface);

/**
 * @brief Decode a JPEG from a file on the SD card.
 * @param path Path to the JPEG file
 * @param out_surface Surface to store the decoded image
 * @return true if decoding was successful
 */
bool blit_jpeg_decode_file(const char *path, blit_surface_t *out_surface);

#endif /* JPEG_HW_H */
