#ifndef BLIT_MEMORY_BOUNDS_H
#define BLIT_MEMORY_BOUNDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { uintptr_t peak; uint32_t failures; } blit_heap_monitor_t;
typedef struct {
    uint32_t capacity, committed, peak_committed, uncommitted, break_failures;
} blit_heap_state_t;

/* Compute an sbrk adjustment without overflowing signed or pointer arithmetic.
 * Failure leaves both the break and the caller's previous address unchanged. */
static inline bool blit_heap_adjust(uintptr_t start, uintptr_t limit,
                                   uintptr_t *current, ptrdiff_t increment,
                                   uintptr_t *previous) {
    uintptr_t position = *current ? *current : start;
    if (start > limit || position < start || position > limit) return false;
    uintptr_t next;
    if (increment >= 0) {
        uintptr_t amount = (uintptr_t)increment;
        if (amount > limit - position) return false;
        next = position + amount;
    } else {
        uintptr_t amount = (uintptr_t)(-(increment + 1)) + 1;
        if (amount > position - start) return false;
        next = position - amount;
    }
    *previous = position;
    *current = next;
    return true;
}

static inline bool blit_heap_adjust_tracked(uintptr_t start, uintptr_t limit,
        uintptr_t *current, ptrdiff_t increment, uintptr_t *previous,
        blit_heap_monitor_t *monitor) {
    if (!blit_heap_adjust(start, limit, current, increment, previous)) {
        if (monitor->failures != UINT32_MAX) ++monitor->failures;
        return false;
    }
    if (*current > monitor->peak) monitor->peak = *current;
    return true;
}
static inline bool blit_heap_read_state(uintptr_t start, uintptr_t limit,
        uintptr_t current, const blit_heap_monitor_t *monitor, blit_heap_state_t *out) {
    uintptr_t position = current ? current : start;
    if (!out || start > limit || position < start || position > limit) return false;
    out->capacity = (uint32_t)(limit - start);
    out->committed = (uint32_t)(position - start);
    out->peak_committed = monitor->peak > start ? (uint32_t)(monitor->peak - start) : 0;
    out->uncommitted = (uint32_t)(limit - position);
    out->break_failures = monitor->failures;
    return true;
}

#endif
