#ifndef BLIT_CRC32_H
#define BLIT_CRC32_H
#include <stdint.h>
#include <stddef.h>
/* IEEE CRC32: start at UINT32_MAX and complement the final accumulator. */
static inline uint32_t blit_crc32_update(uint32_t crc, const void *data, size_t size) {
    const uint8_t *p = data;
    while (size--) {
        crc ^= *p++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc;
}
#endif
