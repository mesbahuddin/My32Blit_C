#include "app_launcher.h"
#include "flash_storage.h"
#include "engine/crc32.h"
#include <string.h>
#include "app.h"
#include "app_manager.h"
#include "blit_executable.h"
#include "input.h"
#include "launcher_menu.h"
#include "core/quadspi.h"
#include "usb_manager.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"
#include <stddef.h>

#define TAG "LAUNCHER"

static blit_app_t _proxy_app;
static char source_identity[24];
void blit_app_set_source_path(const char *path) {
    uint32_t crc = UINT32_MAX, fnv = 2166136261u;
    if (!path || !*path) { source_identity[0] = 0; return; }
    while (*path) {
        uint8_t ch = (uint8_t)*path++;
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        if (ch == 92) ch = '/';
        crc = blit_crc32_update(crc, &ch, 1);
        fnv = (fnv ^ ch) * 16777619u;
    }
    crc = ~crc;
    memcpy(source_identity, "legacy_", 7);
    static const char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < 8; ++i) {
        source_identity[7 + i] = hex[(crc >> (28u - i * 4u)) & 15u];
        source_identity[15 + i] = hex[(fnv >> (28u - i * 4u)) & 15u];
    }
    source_identity[23] = 0;
}

static const blit_game_header_t *_current_header = NULL;
static uint32_t _current_offset = 0;

static void proxy_init(void) {
    // Disable MENU->MSC switch while .blit game is running
    bsp_usb_set_msc_switch_enabled(false);

    if (_current_header && _current_header->init) {
        LOG_INFO(TAG, "Calling game init at %p with offset 0x%lx...", (void *)_current_header->init, _current_offset);
        if (!_current_header->init(_current_offset)) {
            LOG_ERROR(TAG, "Game initialization failed; returning to launcher");
            blit_app_manager_prepare_exit();
            NVIC_SystemReset();
            return;
        }
        LOG_INFO(TAG, "Game init returned.");
    }
}

static void proxy_update(uint32_t time) {
    // Home button is now handled globally by app_manager.c (opens system menu)
    
    if (_current_header && _current_header->tick) {
        _current_header->tick(time);
    }
}

static void proxy_render(uint32_t time) {
    if (_current_header && _current_header->render) {
        static bool first_render = true;
        if (first_render) {
            LOG_INFO(TAG, "First game render call...");
            first_render = false;
        }
        _current_header->render(time);
        static uint32_t render_count = 0;
        if (render_count++ < 5) {
            LOG_INFO(TAG, "Render call %ld finished.", render_count);
        }
    }
}

void blit_app_launch_from_flash(uint32_t flash_offset) {
    LOG_INFO(TAG, "Launching app from flash offset 0x%08lX", flash_offset);

    if (flash_offset % QSPI_FLASH_SECTOR_SIZE || flash_offset > BLIT_APP_PARTITION_SIZE - sizeof(blit_game_header_t)) return;
    // 1. Ensure QSPI is in memory mapped mode
    if (!is_qspi_memorymapped()) {
        LOG_INFO(TAG, "Enabling QSPI memory mapped mode...");
        if (qspi_enable_memorymapped_mode() != HAL_OK) return;
    }

    // Safety: Invalidate caches so the CPU sees the fresh QSPI code BEFORE reading header
    SCB_InvalidateICache();
    /* Invalidate only QSPI cache lines, preserving dirty RAM state. */
    SCB_InvalidateDCache_by_Addr((void *)QSPI_FLASH_ADDRESS, QSPI_FLASH_TOTAL_SIZE);

    // 2. Validate header
    const blit_game_header_t *header = (const blit_game_header_t *)(QSPI_FLASH_ADDRESS + flash_offset);
    if (header->magic != BLIT_GAME_MAGIC) {
        LOG_ERROR(TAG, "Invalid game magic at offset! (Found %08lX)", header->magic);
        return;
    }

    // 2.5. Validate API version
    if (header->api_version_major != BLIT_API_VERSION_MAJOR) {
        LOG_ERROR(TAG, "API version mismatch: app=%d.%d, firmware=%d.%d",
                  header->api_version_major, header->api_version_minor,
                  BLIT_API_VERSION_MAJOR, BLIT_API_VERSION_MINOR);
        blit_app_manager_show_error_overlay("INCOMPATIBLE API VERSION", 3000);
        return;
    }

    uintptr_t base = QSPI_FLASH_ADDRESS + flash_offset;
    if (header->end <= base + sizeof(*header) || header->end > QSPI_FLASH_ADDRESS + BLIT_APP_PARTITION_SIZE) return;
    uintptr_t callbacks[] = {(uintptr_t)header->init, (uintptr_t)header->render, (uintptr_t)header->tick};
    for (unsigned i = 0; i < 3; ++i)
        if (!(callbacks[i] & 1u) || (callbacks[i] & ~1u) < base || (callbacks[i] & ~1u) >= header->end) return;

    _current_header = header;
    _current_offset = flash_offset;

    // 3. Setup proxy app
    _proxy_app.id = source_identity[0] ? source_identity : NULL;
    _proxy_app.name = "QSPI Game";
    _proxy_app.init = proxy_init;
    _proxy_app.update = proxy_update;
    _proxy_app.render = proxy_render;

    // 4. Switch app
    LOG_INFO(TAG, "Switching engine to QSPI app...");

    blit_app_manager_set_app(&_proxy_app);
    
    // We return now. The outer loop in main.c (blit_app_manager_run)
    // will pick up the new _proxy_app on the next iteration.
}
