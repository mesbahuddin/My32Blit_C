#ifndef RUNNING_AVERAGE_H
#define RUNNING_AVERAGE_H

#include <stdint.h>

/**
 * @brief Simple circular buffer based running average
 */
typedef struct {
    float *buffer;
    uint16_t size;
    uint16_t index;
    float sum;
    uint16_t count;
} running_average_t;

static inline void running_average_init(running_average_t *ra, float *buffer, uint16_t size) {
    ra->buffer = buffer;
    ra->size = size;
    ra->index = 0;
    ra->sum = 0.0f;
    ra->count = 0;
    for (uint16_t i = 0; i < size; i++) ra->buffer[i] = 0.0f;
}

static inline void running_average_add(running_average_t *ra, float value) {
    if (ra->count < ra->size) {
        ra->count++;
    } else {
        ra->sum -= ra->buffer[ra->index];
    }
    ra->buffer[ra->index] = value;
    ra->sum += value;
    ra->index = (ra->index + 1) % ra->size;
}

static inline float running_average_get(const running_average_t *ra) {
    if (ra->count == 0) return 0.0f;
    return ra->sum / ra->count;
}

#endif // RUNNING_AVERAGE_H
