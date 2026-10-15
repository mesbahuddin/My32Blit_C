#ifndef BLIT_DIAGNOSTICS_H
#define BLIT_DIAGNOSTICS_H
#include <stdbool.h>
#include <stdint.h>
#include "memory_bounds.h"
#define BLIT_HEAP_TRACKED 1u
#define BLIT_HEAP_ALLOCATOR 2u
#define BLIT_HEAP_ALLOC_FAILURES 4u
typedef struct {
    /* Missing flags mean unavailable, not a measured zero. */
    uint32_t flags;
    blit_heap_state_t state;
    uint32_t allocated_bytes, free_arena_bytes, allocation_failures;
} blit_heap_diagnostics_t;
typedef struct {
    uint32_t capacity, fill, peak_fill;
    uint32_t pushed, consumed, dropped, empty_events;
} blit_pcm_diagnostics_t;
typedef struct {
    uint32_t version, bytes;
    blit_heap_diagnostics_t firmware_heap;
    blit_pcm_diagnostics_t pcm;
} blit_runtime_diagnostics_t;
/* Queries never allocate. Free arena bytes do not describe fragmentation. */
bool blit_get_heap_diagnostics(blit_heap_diagnostics_t *out);
bool blit_get_runtime_diagnostics(blit_runtime_diagnostics_t *out, uint32_t bytes);
#ifndef BLIT_APP_BUILD
void blit_audio_get_diagnostics(blit_pcm_diagnostics_t *out);
#endif
_Static_assert(sizeof(blit_runtime_diagnostics_t) == 72, "Diagnostic wire layout");
#endif
