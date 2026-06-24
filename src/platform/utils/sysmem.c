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

extern uint8_t _end;              /**< Symbol defined in the linker script */
extern uint8_t _estack;           /**< Symbol defined in the linker script */
extern uint32_t _Min_Stack_Size;  /**< Symbol defined in the linker script */

static void* s_heap_end = NULL;   /**< Dynamic heap end tracker */
static void* s_heap_max = NULL;   /**< High-water mark for debugging */

/**
 * @brief   Initialize the heap memory area
 */
static void
heap_init(void)
{
    if (s_heap_end == NULL)
    {
        s_heap_end = &_end;
        s_heap_max = s_heap_end;
    }
}

/**
 * @brief   Adjust the data segment (brk/sbrk implementation)
 * @param   incr Number of bytes to add to the program break
 * @return  Previous program break value on success, or (void*)-1 on error
 */
void*
_sbrk(ptrdiff_t incr)
{
    void* prev_heap_end;

    heap_init();

    prev_heap_end = s_heap_end;

    const uint8_t* heap_limit = (const uint8_t*)0x30048000;
    if (((uint8_t*)s_heap_end + incr) > heap_limit)
    {
        errno = ENOMEM;
        return (void*)-1;
    }

    s_heap_end = (uint8_t*)s_heap_end + incr;

    if (s_heap_end > s_heap_max)
    {
        s_heap_max = s_heap_end;
    }

    return prev_heap_end;
}

/* END OF FILE ----------------------------------------------------------------*/