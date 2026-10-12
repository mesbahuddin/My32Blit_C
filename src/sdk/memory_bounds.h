#ifndef BLIT_MEMORY_BOUNDS_H
#define BLIT_MEMORY_BOUNDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

#endif
