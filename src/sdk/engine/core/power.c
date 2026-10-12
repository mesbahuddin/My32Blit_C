#include "power.h"
#include "brd/backlight.h"
#include "brd/bq24295.h"
#include "bsp_config.h"
#include "engine/input.h"
#include "logger/logger.h"
#include "stm32h7xx_hal.h"

#define INACTIVITY_TIMEOUT_MS     120000UL
#define SLEEP_FADE_DURATION_MS    3000UL
#define SLEEP_FADE_IN_DURATION_MS 500UL
#define OFF_FADE_DURATION_MS      1000UL

/* P5 (b31): dev builds — never auto-sleep. The 2-minute launcher idle
 * timeout puts the STM32 into WFI sleep, which powers down the USB: the
 * CDC disappears and Windows reports "Device not recognized" mid-testing
 * (HW-verified repeatedly; also right after a long game run the launcher
 * resumes with a stale input timestamp and sleeps within seconds). The
 * board stays awake until the power button is held. Flip to 1 to restore
 * battery-friendly auto-sleep. */
#ifndef BLIT_ENABLE_AUTO_SLEEP
#define BLIT_ENABLE_AUTO_SLEEP 0
#endif

static blit_power_state_t _state = BLIT_POWER_IDLE;
static uint32_t _last_input_time = 0;
static uint32_t _fade_start = 0;
static uint32_t _fade_in_start = 0;
static volatile bool _wake_pending = false;

void blit_power_init(void) {
    _state = BLIT_POWER_IDLE;
    _last_input_time = HAL_GetTick();
    _wake_pending = false;

    HAL_NVIC_SetPriority(EXTI9_5_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

    LOG_INFO("POWER", "Power management initialized");
}

void blit_power_wake_interrupt(void) {
    _wake_pending = true;
}

void blit_power_off_request(void) {
    if (_state == BLIT_POWER_IDLE) {
        _state = BLIT_POWER_OFF_FADE;
        _fade_start = HAL_GetTick();
        LOG_INFO("POWER", "Power-off requested");
    }
}

blit_power_state_t blit_power_get_state(void) {
    return _state;
}

// Set both HW backlight AND the global so bsp_sync_outputs() agrees
static void sync_bl(uint8_t brightness) {
    bsp_backlight_set(brightness);
    blit_input.backlight = (float)brightness / 255.0f;
}

void blit_power_tick(uint32_t now_ms, bool input_active) {
    // Handle pending wake from EXTI interrupt
    if (_wake_pending) {
        _wake_pending = false;

        if (_state == BLIT_POWER_SLEEP) {
            _state = BLIT_POWER_IDLE;
            _fade_in_start = now_ms;
            _last_input_time = now_ms;
            LOG_INFO("POWER", "Wake from SLEEP");
        }

        if (_state == BLIT_POWER_OFF) {
            LOG_INFO("POWER", "HOME press from OFF, resetting");
            HAL_Delay(50);
            NVIC_SystemReset();
        }
    }

    // Non-blocking fade-in after wake
    if (_fade_in_start != 0) {
        uint32_t elapsed = now_ms - _fade_in_start;
        if (elapsed >= SLEEP_FADE_IN_DURATION_MS) {
            sync_bl(255);
            _fade_in_start = 0;
        } else {
            float t = (float)elapsed / (float)SLEEP_FADE_IN_DURATION_MS;
            sync_bl((uint8_t)(t * 255.0f));
        }
        return;
    }

    switch (_state) {
        case BLIT_POWER_IDLE:
            if (input_active) {
                _last_input_time = now_ms;
            } else if (BLIT_ENABLE_AUTO_SLEEP &&
                       (now_ms - _last_input_time) >= INACTIVITY_TIMEOUT_MS) {
                _state = BLIT_POWER_SLEEP_FADE;
                _fade_start = now_ms;
                LOG_INFO("POWER", "Inactivity timeout, fading to SLEEP");
            }
            break;

        case BLIT_POWER_SLEEP_FADE: {
            uint32_t elapsed = now_ms - _fade_start;
            if (elapsed >= SLEEP_FADE_DURATION_MS) {
                sync_bl(0);  // CCR=1025 → fully OFF
                _state = BLIT_POWER_SLEEP;
                LOG_INFO("POWER", "Entering SLEEP (WFI)");
            } else {
                float t = 1.0f - ((float)elapsed / (float)SLEEP_FADE_DURATION_MS);
                if (t < 0.0f) t = 0.0f;
                sync_bl((uint8_t)(t * 255.0f));
            }
            break;
        }

        case BLIT_POWER_SLEEP:
            // WFI blocks here until EXTI fires
            SCB_CleanInvalidateDCache();
            __WFI();
            break;

        case BLIT_POWER_OFF_FADE: {
            uint32_t elapsed = now_ms - _fade_start;
            if (elapsed >= OFF_FADE_DURATION_MS) {
                sync_bl(0);
                HAL_Delay(50);

                LOG_INFO("POWER", "BQ24295 shipping mode");
                bsp_battery_charger_shipping_mode();

                _state = BLIT_POWER_OFF;
            } else {
                float t = 1.0f - ((float)elapsed / (float)OFF_FADE_DURATION_MS);
                if (t < 0.0f) t = 0.0f;
                sync_bl((uint8_t)(t * 255.0f));
            }
            break;
        }

        case BLIT_POWER_OFF:
            __WFI();
            break;
    }
}
