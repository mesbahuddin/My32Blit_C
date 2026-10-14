#include <stdint.h>

const uint32_t flash_value = 0x12345678;
volatile uint32_t ordinary_data = 0x11223344, ordinary_bss;
volatile uint32_t __attribute__((section(".dtcm_data"))) hot_data = 0x55667788;
volatile uint32_t __attribute__((section(".dtcm_bss"))) hot_bss;
volatile uint32_t __attribute__((section(".ram_d2"))) d2_data = 0x99aabbcc;
volatile uint32_t __attribute__((section(".ram_d2_bss"))) d2_bss;
const uint32_t *volatile flash_pointer = &flash_value;
volatile uint32_t *volatile ram_pointer = &ordinary_data;
const uint32_t *volatile __attribute__((section(".dtcm_data"))) hot_pointer = &flash_value;
const uint32_t *volatile __attribute__((section(".ram_d2"))) d2_pointer = &flash_value;
const uint32_t *const flash_table[] = {&flash_value};
volatile uint32_t constructor_seen;

static void __attribute__((constructor)) constructor(void) { constructor_seen = *flash_pointer; }
void __libc_init_array(void) {
    extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
    for (void (**p)(void) = __init_array_start; p != __init_array_end; ++p) (*p)();
}
void render(uint32_t time) { (void)time; }
int tick_wrapper(uint32_t time) { (void)time; return 0; }
int c_do_init(void) {
#ifdef PACKAGE_UNSUPPORTED_MOVW
    uint32_t pointer;
    __asm__ volatile("movw %0, #:lower16:flash_value\n\tmovt %0, #:upper16:flash_value" : "=r" (pointer));
    if (!pointer) return 0;
#endif
    const uint32_t *const volatile *table = flash_table;
    return ordinary_data == 0x11223344 && ordinary_bss == 0 &&
        hot_data == 0x55667788 && hot_bss == 0 && d2_data == 0x99aabbcc && d2_bss == 0 &&
        flash_pointer == &flash_value && *flash_pointer == 0x12345678 &&
        hot_pointer == &flash_value && d2_pointer == &flash_value && *table == &flash_value &&
        ram_pointer == &ordinary_data && constructor_seen == 0x12345678;
}
