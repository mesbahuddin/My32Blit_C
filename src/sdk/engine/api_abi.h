#ifndef BLIT_API_ABI_H
#define BLIT_API_ABI_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "diagnostics.h"

#define BLIT_API_EXTENSION_MINOR 1u
#define BLIT_API_EXTENSION_MAGIC 0x31495041u /* API1 */
#define BLIT_CAP_SAVES 1u
#define BLIT_CAP_OUTPUTS 2u
#define BLIT_CAP_DIAGNOSTICS 4u
#define BLIT_API_CORE_TABLE_BYTES 192u
#define BLIT_API_DIAGNOSTICS_TABLE_BYTES 196u
#define BLIT_API_DIAGNOSTICS_MINOR 2u

typedef struct {
    uint16_t version_major;
    uint16_t version_minor;
    uint8_t pad[48];
    void *channels_ptr;
    void (*set_screen_mode)(uint32_t mode);
    void (*set_screen_palette)(const void *colours, int num_cols);
    uint32_t (*now)(void);
    uint32_t (*random)(void);
    void (*exit)(bool is_error);
    void (*debug)(const char *message);
    void *(*open_file)(const char *file, int mode);
    int32_t (*read_file)(void *fh, uint32_t offset, uint32_t length, char *buffer);
    int32_t (*write_file)(void *fh, uint32_t offset, uint32_t length, const char *buffer);
    int32_t (*close_file)(void *fh);
    uint32_t (*get_file_length)(void *fh);
    bool (*is_storage_available)(void);
    uint8_t *(*get_screen_data)(void);
    uint32_t *volume_ptr;
    void (*set_framebuffer)(uint8_t *data, uint32_t max_size, uint32_t max_w, uint32_t max_h);
    /* QSPI asset cache (P2): copies an SD file into QSPI flash at the given
     * offset using full content verification in launcher context.
     * Returns 0 on success/already-cached, nonzero on failure. */
    int (*cache_file)(const char *sd_path, uint32_t flash_offset);
    /* P3.3: request a display flip. The app-manager loop normally calls
     * bsp_display_flip() every frame, but SDLPoP blocks inside the game's
     * init() — so the app requests the flip itself. Appended at the end so
     * older .blit games (built against the shorter table) still work. */
    void (*flip)(void);
    /* P3.3: watchdog feed. The game blocks inside init(), so the app feeds
     * the IWDG itself; a hang resets the board after ~15s. */
    void (*wdg_kick)(void);
    /* P4 (b25): drain the USB CDC log ring (see api_log_tick). */
    void (*log_tick)(void);
    /* P5 (b33): live input poll (see api_input_tick). */
    void (*input_tick)(void);
    /* P5 (b39): system menu overlay (see api_menu_*). */
    void (*menu_toggle)(void);
    void (*menu_tick)(void);
    int (*menu_active)(void);
    /* P6: game-PCM audio ring (see api_pcm_*). */
    void (*pcm_push)(const int16_t *samples, int count);
    int (*pcm_fill)(void);
    uint32_t extension_magic;
    uint32_t table_bytes;
    uint32_t capabilities;
    bool (*set_save_identity)(const char *identity);
    bool (*save_data)(const void *data, uint32_t size, int slot);
    bool (*load_data)(void *data, uint32_t size, int slot);
    bool (*remove_save)(int slot);
    bool (*apply_outputs)(float vibration, float backlight, uint32_t rgba);
    bool (*get_save_path)(char *path, uint32_t length);
    bool (*get_diagnostics)(blit_runtime_diagnostics_t *out, uint32_t bytes);
} blit_api_table_t;

typedef struct {
    uint16_t pad[2];
    uint32_t buttons_state;
    uint32_t buttons_pressed;
    uint32_t buttons_released;
    uint32_t buttons_hack_left;
    uint32_t buttons_hack_right;
    float vibration;
    float joystick_x;
    float joystick_y;
    float tilt_x;
    float tilt_y;
    float tilt_z;
    uint8_t LED_r, LED_g, LED_b, LED_a;
    uint8_t pad2[32];
    void (*message_received)(const uint8_t *data, uint16_t len);
    uint8_t pad3[3];
    bool tick_function_changed;
    uint8_t pad4[3];
} blit_api_data_t;


#define API_TABLE ((blit_api_table_t *)0x0000f800)
#define API_DATA ((blit_api_data_t *)0x0000f900)
_Static_assert(sizeof(void *) == 4, "32-bit firmware ABI required");
_Static_assert(offsetof(blit_api_table_t, channels_ptr) == 52, "Legacy channels offset");
_Static_assert(offsetof(blit_api_table_t, open_file) == 80, "Legacy file offset");
_Static_assert(offsetof(blit_api_table_t, cache_file) == 116, "Legacy cache offset");
_Static_assert(offsetof(blit_api_table_t, pcm_fill) == 152, "Legacy final field offset");
_Static_assert(offsetof(blit_api_table_t, extension_magic) == 156, "Legacy table prefix length");
_Static_assert(offsetof(blit_api_table_t, get_diagnostics) == 192, "Preserve API 1.1 prefix");
_Static_assert(sizeof(blit_api_table_t) == BLIT_API_DIAGNOSTICS_TABLE_BYTES, "Extended table layout");
_Static_assert(sizeof(blit_api_table_t) <= 256, "Table must precede API_DATA");
_Static_assert(offsetof(blit_api_data_t, buttons_state) == 4, "Legacy input offset");
_Static_assert(offsetof(blit_api_data_t, vibration) == 24, "Legacy vibration offset");
_Static_assert(offsetof(blit_api_data_t, joystick_x) == 28, "Legacy joystick offset");
_Static_assert(sizeof(blit_api_data_t) == 96, "Legacy mutable data layout");

static inline bool blit_api_extension_has(const blit_api_table_t *table, uint32_t capability) {
    /* Never inspect the appended fields of a 1.0 table. */
    return table && table->version_major == 1 && table->version_minor >= BLIT_API_EXTENSION_MINOR &&
        table->extension_magic == BLIT_API_EXTENSION_MAGIC &&
        table->table_bytes >= BLIT_API_CORE_TABLE_BYTES && table->table_bytes <= 256 &&
        (table->capabilities & capability) == capability &&
        (!(capability & BLIT_CAP_DIAGNOSTICS) ||
         (table->version_minor >= BLIT_API_DIAGNOSTICS_MINOR && table->table_bytes >= BLIT_API_DIAGNOSTICS_TABLE_BYTES));
}
static inline bool blit_api_diagnostics_available(const blit_api_table_t *table) {
    return blit_api_extension_has(table, BLIT_CAP_DIAGNOSTICS) &&
        table->version_minor >= BLIT_API_DIAGNOSTICS_MINOR &&
        table->table_bytes >= BLIT_API_DIAGNOSTICS_TABLE_BYTES;
}
#endif
