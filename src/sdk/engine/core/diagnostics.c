#include "engine/diagnostics.h"
#include <malloc.h>
#include <string.h>
extern bool blit_heap_get_state(blit_heap_state_t *out) __attribute__((weak));
extern uint32_t blit_allocation_failures(void) __attribute__((weak));
bool blit_get_heap_diagnostics(blit_heap_diagnostics_t *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    if (blit_heap_get_state && blit_heap_get_state(&out->state)) out->flags |= BLIT_HEAP_TRACKED;
    struct mallinfo info = mallinfo();
    if (info.uordblks >= 0 && info.fordblks >= 0) {
        out->flags |= BLIT_HEAP_ALLOCATOR;
        out->allocated_bytes = (uint32_t)info.uordblks;
        out->free_arena_bytes = (uint32_t)info.fordblks;
    }
    if (blit_allocation_failures) {
        out->flags |= BLIT_HEAP_ALLOC_FAILURES;
        out->allocation_failures = blit_allocation_failures();
    }
    return true;
}
#ifndef BLIT_APP_BUILD
bool blit_get_runtime_diagnostics(blit_runtime_diagnostics_t *out, uint32_t bytes) {
    if (!out || bytes < sizeof(*out)) return false;
    memset(out, 0, sizeof(*out));
    out->version = 1;
    out->bytes = sizeof(*out);
    blit_get_heap_diagnostics(&out->firmware_heap);
    blit_audio_get_diagnostics(&out->pcm);
    return true;
}
#endif
