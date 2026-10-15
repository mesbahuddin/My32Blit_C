#ifndef BLIT_ENGINE_H
#define BLIT_ENGINE_H

#include "blit_executable.h"
#include "api.h"
#include "graphics/surface.h"
#include "graphics/primitive.h"
#include "graphics/text.h"
#include "graphics/pixel_format.h"
#include "engine/input.h"
#include "engine/audio/audio.h"
#include "engine/timer.h"
#include "engine/tween.h"
#include "engine/particle.h"
#include "engine/file.h"
#include "engine/save.h"
#include "logger/logger.h"

#ifdef BLIT_APP_BUILD
#include "app_callbacks.h"
#endif

/* Performance annotations — place hot code in ITCM and hot data in DTCM */
#define HOT_CODE  __attribute__((section(".itcm")))
#define HOT_DATA  __attribute__((section(".dtcm_data")))
#define HOT_BSS   __attribute__((section(".dtcm_bss")))
#define D2_DATA   __attribute__((section(".ram_d2")))
#define D2_BSS    __attribute__((section(".ram_d2_bss")))

extern blit_surface_t blit_fb;

void blit_engine_init(void);
void blit_set_screen_mode(blit_screen_mode_t mode);
void blit_set_screen_palette(const uint8_t *colours, int num_cols);
uint32_t blit_now(void);
uint32_t blit_now_us(void);
uint32_t blit_random(void);

const char *blit_get_launch_path(void);
void blit_set_launch_path(const char *path);

/** @brief Cache an SD file into QSPI flash at the given offset (P2).
 *  @return 0 on success/already-cached, nonzero on failure. */
int blit_cache_file(const char *sd_path, uint32_t flash_offset);

/** @brief Reboot into DFU bootloader for firmware update. */
void blit_enter_dfu(void);

#endif // BLIT_ENGINE_H
