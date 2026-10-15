/**
 * @file       bsp.h
 * @brief      Board Support Package (BSP) for the 32blit STM32H7 console
 * @details    Aggregates hardware configuration and exposes a unified API for
 *             system-level hardware initialization. Manages the two-stage
 *             hardware initialization sequence:
 *             - Stage 0: Core system setup (MPU, Caches, Clocks, HAL).
 *             - Stage 1: Peripheral setup (GPIO, UART, NVIC).
 *
 * @version    1.1
 * @date       2026-04-23
 */

#ifndef BSP_H
#define BSP_H

#include "bsp_config.h"
#include "error_handler.h"
#include "core/timers.h"
#include "brd/leds.h"
#include "brd/backlight.h"
#include "brd/display.h"
#include "core/dma.h"
#include "core/spi.h"
#include "core/dma2d.h"
#include "core/ltdc.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* P3.3: independent watchdog (last-resort recovery for the blocking game).
 * bsp_watchdog_init() is called at the end of bsp_init(); the app feeds the
 * IWDG via the wdg_kick API entry (see api.c / api_bridge.c). */
void bsp_watchdog_init(void);
void bsp_watchdog_kick(void);

/**
 * @brief   Initialize Board Support Package and all components
 * @details Performs the complete two-stage hardware initialization:
 *          1. Core system (MPU, I/D-cache, Clocks @ 480 MHz).
 *          2. Peripherals (GPIO, USART3 for logging).
 *
 * @return  true if initialization successful, false otherwise
 */
bool bsp_init(void);

void bsp_sync_outputs(void);

#ifdef __cplusplus
}
#endif

#endif /* BSP_H */
