/**
 * @file    usb_manager.h
 * @brief   High-level USB device management for 32Blit.
 * @details Handles dynamic switching between CDC (Virtual COM Port) and 
 *          MSC (Mass Storage Class) modes. Manages the underlying ST USB 
 *          device stack and provides user-facing mode control.
 * 
 *          Features:
 *          - Dual-mode operation (CDC/MSC).
 *          - Automatic mode switching via long-press on MENU button.
 *          - Visual feedback via LEDs during transition.
 * 
 * @author  Antigravity
 * @date    2026-04-25
 */

#ifndef BSP_USB_MANAGER_H
#define BSP_USB_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief USB Device Operation Modes.
 */
typedef enum {
    USB_MODE_CDC, ///< Virtual COM Port for logging and debugging.
    USB_MODE_MSC  ///< SD Card Mass Storage for file transfer.
} bsp_usb_mode_t;

/**
 * @brief  Initialize the USB Manager.
 * @note   Configures the hardware and starts the USB stack in the default mode (CDC).
 */
void bsp_usb_init(void);

/**
 * @brief  Switch the USB device to a different mode.
 * @param  mode The new mode to activate.
 * @note   This function will de-initialize the current stack and re-initialize 
 *         with the new class descriptors.
 */
void bsp_usb_set_mode(bsp_usb_mode_t mode);

/**
 * @brief  Retrieve the current active USB mode.
 * @return bsp_usb_mode_t enumeration value.
 */
bsp_usb_mode_t bsp_usb_get_mode(void);

/**
 * @brief  Periodic tick for the USB manager.
 * @details Monitors hardware inputs (MENU button) for mode switching requests 
 *          and handles internal state transitions.
 * @note   Should be called at a regular interval (e.g., from the main loop).
 */
void bsp_usb_tick(void);

/**
 * @brief  Enable or disable the MENU-button MSC mode switch.
 * @param  enabled true to allow MSC switching (default), false to disable it.
 * @note   Should be disabled when a .blit game is running — MSC is only useful in the launcher.
 */
void bsp_usb_set_msc_switch_enabled(bool enabled);

#endif // BSP_USB_MANAGER_H
