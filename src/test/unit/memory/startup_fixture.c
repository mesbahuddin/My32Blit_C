#include <stdint.h>

volatile uint32_t ordinary_data = 0x11223344;
volatile uint32_t ordinary_bss;
volatile uint32_t __attribute__((section(".dtcm_data"))) hot_data = 0x55667788;
volatile uint32_t __attribute__((section(".dtcm_bss"))) hot_bss;
volatile uint32_t __attribute__((section(".ram_d2"))) d2_data = 0x99aabbcc;
volatile uint32_t __attribute__((section(".ram_d2_bss"))) d2_bss;

#ifdef MEMORY_OVERSIZE_D2
volatile uint8_t __attribute__((section(".ram_d2"))) oversized[16 * 1024];
#endif
#ifdef MEMORY_OVERSIZE_HOT
volatile uint8_t __attribute__((section(".dtcm_data"))) oversized[60 * 1024];
#endif

void __libc_init_array(void) { }
void render(uint32_t time) { (void)time; }
int tick_wrapper(uint32_t time) { (void)time; return 0; }
int c_do_init(void) {
#if defined(MEMORY_OVERSIZE_D2) || defined(MEMORY_OVERSIZE_HOT)
    return oversized[0];
#else
    return ordinary_data == 0x11223344 && ordinary_bss == 0 &&
           hot_data == 0x55667788 && hot_bss == 0 &&
           d2_data == 0x99aabbcc && d2_bss == 0;
#endif
}
