/**
 * @file      sysmem.c
 * @brief     System memory management implementation
 * @details   Provides heap memory management for malloc() and free() functions
 *            using newlib's _sbrk() implementation.
 */

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include "memory_bounds.h"

extern uint8_t __heap_start;
extern uint8_t __heap_end;
static uintptr_t s_heap_end;
static blit_heap_monitor_t heap_monitor;
bool blit_heap_get_state(blit_heap_state_t *out) {
    return blit_heap_read_state((uintptr_t)&__heap_start, (uintptr_t)&__heap_end,
                               s_heap_end, &heap_monitor, out);
}

/**
 * @brief   Adjust the data segment (brk/sbrk implementation)
 * @param   incr Number of bytes to add to the program break
 * @return  Previous program break value on success, or (void*)-1 on error
 */
void*
_sbrk(ptrdiff_t incr)
{
    uintptr_t previous;
    if (!blit_heap_adjust_tracked((uintptr_t)&__heap_start, (uintptr_t)&__heap_end,
                          &s_heap_end, incr, &previous, &heap_monitor)) {
        errno = ENOMEM;
        return (void*)-1;
    }
    return (void *)previous;
}

/* END OF FILE ----------------------------------------------------------------*/
