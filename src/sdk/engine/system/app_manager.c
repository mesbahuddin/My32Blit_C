#include "app_manager.h"
#include "engine.h"
#include "profiler.h"
#include "api.h"
#include "save.h"
#include "file.h"
#include "audio/audio.h"
#include "input.h"
#include "menu_system.h"
#include "power.h"
#include "brd/display.h"
#include "bsp.h"
#include "stm32h7xx_hal.h"
#include "usb_manager.h"
#include "graphics/surface.h"
#include "graphics/text.h"
#include "graphics/primitive.h"

// BSP hooks (forward declared or via headers)
extern void bsp_input_update(void);
extern void bsp_i2c_tick(void);
extern void bsp_sync_outputs(void);
extern void bsp_usb_tick(void);

// SD card detection
extern bool bsp_sd_card_is_present(void);
extern bool bsp_sd_card_is_mounted(void);
extern bool bsp_sd_card_init(void);
extern void bsp_sd_card_deinit(void);

#include "logger/logger.h"

static const blit_app_t *_current_app = NULL;
static uint32_t _fps = 0;
static uint32_t _frame_count = 0;
static uint32_t _last_fps_update = 0;

// Error overlay state
static bool _error_overlay_active = false;
static uint32_t _error_overlay_end_time = 0;
static const char *_error_overlay_message = NULL;

// Button long-press state
static uint32_t _home_press_start = 0;
static bool _home_longpress_triggered = false;

// Power management input tracking
static bool _power_input_active = false;

// 100Hz fixed-timestep game tick loop state (parity with C++ SDK engine.cpp)
static const uint32_t _update_rate_ms = 10;
static uint32_t _pending_update_time = 0;
static uint32_t _last_tick_time = 0;
static uint32_t _last_state = 0;
static bool _last_menu_active = false;
static const blit_app_t *_last_app = NULL;


void blit_app_manager_init(void) {
    blit_engine_init();
    blit_api_init();
    blit_profiler_init();
    blit_menu_system_init();
    blit_power_init();
    _current_app = NULL;
    _fps = 0;
    _frame_count = 0;
    _last_fps_update = HAL_GetTick();

    _pending_update_time = 0;
    _last_tick_time = 0;
    _last_state = 0;
    _last_menu_active = false;
    _last_app = NULL;
}

void blit_app_manager_prepare_exit(void) {
    blit_file_close_all();
    blit_audio_reset();
    blit_vibration = 0.0f;
    blit_backlight = 1.0f;
    blit_LED = (blit_pen_t){0, 0, 0, 255};
    bsp_sync_outputs();
    blit_save_set_context(NULL);
}
void blit_app_manager_set_app(const blit_app_t *app) {
    blit_app_manager_prepare_exit();
    _current_app = app;
    blit_save_set_context(app ? app->id : NULL);
    if (_current_app && _current_app->init) {
        _current_app->init();
    }
}

const blit_app_t* blit_app_manager_get_app(void) {
    return _current_app;
}

void blit_app_manager_run(void) {

    while (1) {
        blit_profiler_start_frame();
        uint32_t now = HAL_GetTick();

        /* 0. Power Management */
        blit_power_tick(now, _power_input_active);
        _power_input_active = false;

        /* 1. Hardware Polling */
        bsp_input_update();
        bsp_i2c_tick();
        bsp_usb_tick();
        blit_api_update();

        // SD card hot-detect
        static bool _sd_was_present = false;
        static bool _sd_first = true;
        if (_sd_first) {
            _sd_was_present = bsp_sd_card_is_present();
            _sd_first = false;
        }
        bool sd_present = bsp_sd_card_is_present();
        if (sd_present && !_sd_was_present) {
            bsp_sd_card_init();
        } else if (!sd_present && _sd_was_present) {
            bsp_sd_card_deinit();
        }
        _sd_was_present = sd_present;

        if (blit_input.buttons.pressed || blit_input.buttons.state) {
            _power_input_active = true;
        }

        /* 1.5 Button Handling */
        if (blit_buttons_pressed(BLIT_BUTTON_HOME)) {
            LOG_INFO("APP", "HOME button pressed, toggling menu");
            blit_menu_system_toggle();
        }
        if (blit_buttons_state(BLIT_BUTTON_HOME)) {
            if (_home_press_start == 0) {
                _home_press_start = now;
            } else if (!_home_longpress_triggered && (now - _home_press_start >= 1000)) {
                _home_longpress_triggered = true;
                LOG_INFO("APP", "HOME long-press: exiting to launcher");
                blit_app_manager_prepare_exit();
                HAL_Delay(50);
                NVIC_SystemReset();
            }
        } else {
            _home_press_start = 0;
            _home_longpress_triggered = false;
        }

        bool menu_active = blit_menu_system_is_active();
        bsp_usb_mode_t usb_mode = bsp_usb_get_mode();

        // Reset game loop clock on transition (app change or menu toggle) to avoid catch-up bursts
        if (menu_active != _last_menu_active || _current_app != _last_app) {
            _last_menu_active = menu_active;
            _last_app = _current_app;
            _last_tick_time = now;
            _pending_update_time = 0;

            extern void bsp_audio_set_enabled(bool enabled);
            bsp_audio_set_enabled(!menu_active);
        }

        // Initialize clock if not yet set
        if (_last_tick_time == 0) {
            _last_tick_time = now;
        }

        // 100Hz Fixed-Timestep Tick Catch-Up
        uint32_t dt = now - _last_tick_time;
        if (dt > 100) {
            dt = 100; // Cap to 100ms max to prevent spiral of death
        }
        _pending_update_time += dt;

        while (_pending_update_time >= _update_rate_ms) {
            // Recompute button transition flags for this specific tick
            uint32_t changed = blit_input.buttons.state ^ _last_state;
            blit_input.buttons.pressed = changed & blit_input.buttons.state;
            blit_input.buttons.released = changed & _last_state;
            _last_state = blit_input.buttons.state;

            uint32_t tick_time = now - _pending_update_time;

            if (usb_mode != USB_MODE_MSC && !_error_overlay_active) {
                if (menu_active) {
                    blit_menu_system_update();
                } else if (_current_app && _current_app->update) {
                    _current_app->update(tick_time);
                }
            }

            _pending_update_time -= _update_rate_ms;
        }
        _last_tick_time = now;

        /* 2. Render */
        {
            if (usb_mode == USB_MODE_MSC) {
                blit_fb.pen = (blit_pen_t){0, 0, 0, 180};
                blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 0, 320, 240));
                blit_fb.pen = (blit_pen_t){0, 150, 255, 255};
                blit_surface_text(&blit_fb, "USB MASS STORAGE ACTIVE", &blit_minimal_font, blit_point_init(160, 100), true, BLIT_ALIGN_CENTER_H);
                blit_fb.pen = (blit_pen_t){255, 255, 255, 255};
                blit_surface_text(&blit_fb, "SD Card is now controlled by PC", &blit_minimal_font, blit_point_init(160, 120), true, BLIT_ALIGN_CENTER_H);
                blit_fb.pen = (blit_pen_t){150, 150, 150, 255};
                blit_surface_text(&blit_fb, "Hold MENU for 2s to exit", &blit_minimal_font, blit_point_init(160, 200), true, BLIT_ALIGN_CENTER_H);
            } else if (_error_overlay_active) {
                if (HAL_GetTick() >= _error_overlay_end_time) {
                    _error_overlay_active = false;
                    _error_overlay_message = NULL;
                } else {
                    blit_fb.pen = (blit_pen_t){0, 0, 0, 200};
                    blit_surface_fill_rect(&blit_fb, blit_rect_init(0, 0, 320, 240));
                    blit_fb.pen = (blit_pen_t){255, 50, 50, 255};
                    blit_surface_text(&blit_fb, "ERROR", &blit_minimal_font, blit_point_init(160, 80), true, BLIT_ALIGN_CENTER_H);
                    blit_fb.pen = (blit_pen_t){255, 200, 200, 255};
                    if (_error_overlay_message) {
                        blit_surface_text(&blit_fb, _error_overlay_message, &blit_minimal_font, blit_point_init(160, 120), true, BLIT_ALIGN_CENTER_H);
                    }
                    blit_fb.pen = (blit_pen_t){150, 150, 150, 255};
                    blit_surface_text(&blit_fb, "Returning to launcher...", &blit_minimal_font, blit_point_init(160, 180), true, BLIT_ALIGN_CENTER_H);
                }
            } else if (_current_app) {
                blit_profiler_end_logic();

                if (_current_app->render) {
                    _current_app->render(now);
                }
            }

            if (blit_menu_system_is_active()) {
                blit_menu_system_render(&blit_fb);
            }

            /* Display flip (triggers VBlank + DMA2D copy) */
            bsp_display_flip();

            /* P3.3: feed the IWDG every frame so the launcher menu and
             * normal apps stay alive. The SDLPoP game blocks inside its
             * init(), stalling this loop — the game then feeds the watchdog
             * itself (wdg_kick API from its present/loads), so the IWDG only
             * fires when everything (loop AND game) is stuck. */
            bsp_watchdog_kick();
            blit_profiler_end_render();
        }

        /* 3. Hardware Outputs Sync */
        bsp_sync_outputs();

        /* 4. Metrics */
        _frame_count++;
        if (now - _last_fps_update >= 1000) {
            _fps = _frame_count;
            _frame_count = 0;
            _last_fps_update = now;
        }
        blit_profiler_update(_frame_count, _fps);

    }
}

uint32_t blit_app_manager_get_fps(void) {
    return _fps;
}

void blit_app_manager_show_error_overlay(const char *message, uint32_t duration_ms) {
    _error_overlay_message = message;
    _error_overlay_active = true;
    _error_overlay_end_time = HAL_GetTick() + duration_ms;
}
 
