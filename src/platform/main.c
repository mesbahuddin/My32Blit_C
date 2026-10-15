/**
 * @file    main.c
 * @brief   Main entry point for 32Blit RetroGo firmware
 * @details Provides the primary application entry point.
 *          This firmware runs on STM32H750VBTX.
 */

#include "bsp.h"
#include "core/quadspi.h"
#include "engine/blit_executable.h"
#include "app_launcher.h"
#include "flash_installer.h"
#include "game_browser.h"
#include "metadata.h"
#include "bsp/core/jpeg_hw.h"
#include "launcher_menu.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_it.h"
#include "ff.h"
#include <stdio.h>
#include <stdlib.h>
#include "test_audio.h"


#include "core/i2c_manager.h"
#include "engine/input.h"
#include "engine/app.h"
#include "engine/app_manager.h"
#include "engine/file.h"

extern const blit_app_t app_test_input;
extern const blit_app_t app_test_audio;
extern const blit_app_t app_test_graphics;
extern const blit_app_t app_test_storage;
extern const blit_app_t app_snake;
extern const blit_app_t app_integration_demo;
extern const blit_app_t app_test_tilemap;
extern const blit_app_t app_test_mode7;
extern const blit_app_t app_test_vfx;
extern const blit_app_t app_test_audio_stream;
extern const blit_app_t app_test_ui;
extern const blit_app_t app_test_screen_modes;
extern const blit_app_t app_test_rng;
extern const blit_app_t app_test_jpeg;
extern const blit_app_t app_test_battery;
extern const blit_app_t app_test_new_apis;
extern const blit_app_t app_test_calibration;

// No static apps defined - using auto-launcher and default dashboard

// Legacy hardware verification tests removed. 
// Use the Integration Dashboard for live hardware monitoring.

/**
 * @brief   Application entry point
 * @return  int
 */
int
main(void)
{
    /* Initialize BSP - two-stage initialization (core then peripherals) */
    if (!bsp_init())
    {
        while (1)
        {
            /* Fatal error */
        }
    }

    /* 500ms delay to allow serial monitor to connect */
    HAL_Delay(2000);

    LOG_INFO("MAIN", "Engine Booting...");

    /* Report a crash that occurred on the previous boot (core fault handlers
     * record the frame to retained DTCM SRAM, then reset instead of hanging —
     * see stm32h7xx_it.c). */
    {
        uint32_t kind, pc, lr, psr, cfsr, hfsr, mmfar, bfar;
        if (blit_crash_log_consume(&kind, &pc, &lr, &psr, &cfsr, &hfsr, &mmfar, &bfar)) {
            static const char *names[] = {
                "?", "HARD FAULT", "MEM MANAGE FAULT", "BUS FAULT", "USAGE FAULT", "NMI"
            };
            LOG_ERROR("MAIN", "*** CRASH ON PREVIOUS BOOT: %s ***",
                      (kind >= 1 && kind <= 5) ? names[kind] : "UNKNOWN");
            LOG_ERROR("MAIN", "    PC=0x%08lX  LR=0x%08lX  PSR=0x%08lX",
                      (unsigned long)pc, (unsigned long)lr, (unsigned long)psr);
            LOG_ERROR("MAIN", "    CFSR=0x%08lX  HFSR=0x%08lX  MMFAR=0x%08lX  BFAR=0x%08lX",
                      (unsigned long)cfsr, (unsigned long)hfsr,
                      (unsigned long)mmfar, (unsigned long)bfar);
        }
    }

    /* Initialize App Manager */
    blit_app_manager_init();

#ifdef BLIT_STORAGE_SELF_TEST
    extern void blit_storage_hwtest_run(void);
    blit_storage_hwtest_run();
#endif

#ifdef BLIT_TEST_APP_PATH
    /* Opt-in hardware relocation test. Standard builds never enter here.
     * This overwrites only the selected app-cache sectors, not game assets. */
    LOG_INFO("TEST", "Installing %s at 0x%08lX", BLIT_TEST_APP_PATH, (unsigned long)BLIT_TEST_APP_OFFSET);
    if (flash_install_from_sd(BLIT_TEST_APP_PATH, BLIT_TEST_APP_OFFSET)) {
        blit_app_set_source_path(BLIT_TEST_APP_PATH);
        blit_app_launch_from_flash(BLIT_TEST_APP_OFFSET);
        blit_app_manager_run();
    }
    LOG_ERROR("TEST", "Test package installation failed; returning to launcher");
#endif

    /* Graphical Launcher */
    blit_game_browser_scan();
    blit_app_manager_set_app(&blit_launcher_app);
    blit_app_manager_run();

    // Should never reach here
    while (1)
    {
    }
}

/* END OF FILE ----------------------------------------------------------------*/
