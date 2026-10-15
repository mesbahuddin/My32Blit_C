/* Opt-in public allocator tracking: no bookkeeping allocation of its own. */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
extern void *__real_malloc(size_t size);
extern void *__real_calloc(size_t count, size_t size);
extern void *__real_realloc(void *pointer, size_t size);
static uint32_t failures;
static void *record(void *pointer, bool requested) {
    if (!pointer && requested && failures != UINT32_MAX) ++failures;
    return pointer;
}
void *__wrap_malloc(size_t size) { return record(__real_malloc(size), size != 0); }
void *__wrap_calloc(size_t count, size_t size) { return record(__real_calloc(count, size), count != 0 && size != 0); }
void *__wrap_realloc(void *pointer, size_t size) { return record(__real_realloc(pointer, size), size != 0); }
uint32_t blit_allocation_failures(void) { return failures; }
