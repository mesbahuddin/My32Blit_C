#include "engine/graphics/decode/image.h"
#include "stb_image.h"
#include "engine/file.h"
#include "core/jpeg_hw.h"
#include "logger/logger.h"
#include <string.h>
#include <stdlib.h>

#define TAG "IMAGE"

bool blit_image_load_buffer(blit_surface_t *s, const uint8_t *ptr, uint32_t len) {
    if (!ptr || len < 4) return false;

    // 1. Try Hardware JPEG if it looks like a JPEG
    if (ptr[0] == 0xFF && ptr[1] == 0xD8) {
        LOG_INFO(TAG, "Attempting Hardware JPEG decode...");
        if (blit_jpeg_decode_buffer(ptr, len, s)) {
            return true;
        }
        LOG_WARN(TAG, "Hardware JPEG failed, falling back to software.");
    }

    // 2. Software Fallback (stb_image)
    int w, h, n;
    unsigned char *data = stbi_load_from_memory(ptr, len, &w, &h, &n, 4);
    if (data) {
        blit_surface_init(s, data, BLIT_FORMAT_RGBA, blit_size_init(w, h));
        return true;
    }

    LOG_ERROR(TAG, "Failed to decode image from buffer (stb_image: %s).", stbi_failure_reason());
    return false;
}

bool blit_image_load_file(blit_surface_t *s, const char *path) {
    // 1. Try Hardware JPEG if extension is .jpg or .jpeg
    const char *ext = strrchr(path, '.');
    if (ext && (strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".jpeg") == 0)) {
        LOG_INFO(TAG, "Attempting Hardware JPEG decode from file...");
        if (blit_jpeg_decode_file(path, s)) {
            return true;
        }
        LOG_WARN(TAG, "Hardware JPEG failed, falling back to software.");
    }

    // 2. Software Fallback
    // Since we don't have stdio for stbi_load, we read the file ourselves
    blit_file_t f = blit_file_open(path, BLIT_FILE_READ);
    if (!f.fh) return false;

    uint32_t len = f.size;
    uint8_t *buffer = malloc(len);
    if (!buffer) {
        blit_file_close(&f);
        return false;
    }

    blit_file_read(&f, 0, len, (char *)buffer);
    blit_file_close(&f);

    bool success = blit_image_load_buffer(s, buffer, len);
    free(buffer);

    return success;
}
