#include "flash_storage.h"
#include "app_manager.h"
#include "launcher_menu.h"
#include "audio/audio.h"
#include "stm32h7xx_hal.h"

static bool busy;
bool flash_storage_begin(void) {
    const blit_app_t *app = blit_app_manager_get_app();
    if (busy || __get_IPSR() || (app && app != &blit_launcher_app)) return false;
    /* Even a firmware app's audio callback may dereference QSPI assets. */
    for (unsigned i = 0; i < BLIT_CHANNEL_COUNT; ++i)
        if (blit_channels && blit_channels[i].wave_buffer_callback) return false;
    busy = true;
    return true;
}
void flash_storage_end(void) { busy = false; }
