/**
 * @file    usb_manager.c
 * @brief   Implementation of dynamic USB mode switching.
 * @details This module manages the lifecycle of the ST USB Device stack.
 *          It supports on-the-fly switching between Virtual COM Port (CDC) 
 *          and Mass Storage (MSC) classes, allowing the same physical 
 *          hardware to be used for both debugging and file transfer.
 * 
 *          Crystal-less operation is supported via HSI48 and CRS (Clock 
 *          Recovery System) as initialized in the BSP.
 * 
 * @author  Antigravity
 * @date    2026-04-25
 */

#include "usb_manager.h"
#include "stm32h7xx_hal.h"
#include "brd/leds.h"
#include "brd/sd_card.h"
#include "engine/input.h"
#include "logger/logger.h"
#include "logger/log_sink.h"
#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"
#include "usbd_msc.h"
#include "usbd_storage_if.h"

/* Handle for the USB device middleware */
USBD_HandleTypeDef hUsbDeviceHS;

/* Reference to the high-speed descriptor set defined in usbd_desc.c */
extern USBD_DescriptorsTypeDef HS_Desc;

/* Internal State */
static bsp_usb_mode_t current_mode = USB_MODE_CDC; ///< Active operation mode
static uint32_t menu_press_start = 0;              ///< Tick count when MENU button was first pressed
static bool switching_mode = false;               ///< Guard flag to prevent multiple triggers per press
static bool msc_switch_enabled = true;            ///< Whether MENU->MSC switching is allowed

/**
 * @brief  Initializes the USB stack in CDC mode by default.
 */
void bsp_usb_init(void) {
    LOG_INFO("USB", "Initializing USB (CDC mode)...");
    current_mode = USB_MODE_CDC;
    
    // Initialize standard core
    if (USBD_Init(&hUsbDeviceHS, &HS_Desc, DEVICE_HS) != USBD_OK) {
        LOG_ERROR("USB", "USBD_Init failed");
        return;
    }
    
    // Register CDC class
    if (USBD_RegisterClass(&hUsbDeviceHS, &USBD_CDC) != USBD_OK) {
        LOG_ERROR("USB", "CDC Register failed");
        return;
    }
    
    // Bind Virtual COM interface operations
    if (USBD_CDC_RegisterInterface(&hUsbDeviceHS, &USBD_Interface_fops_HS) != USBD_OK) {
        LOG_ERROR("USB", "CDC IF Register failed");
        return;
    }
    
    // Start hardware
    USBD_Start(&hUsbDeviceHS);
    
    // Visual indicator: Green = CDC (Ready for logs)
    bsp_led_set_rgb(0, 255, 0); 
}

/**
 * @brief  Transitions the USB stack between modes.
 * @param  mode The target mode to activate.
 */
void bsp_usb_set_mode(bsp_usb_mode_t mode) {
    if (current_mode == mode) return;

    LOG_INFO("USB", "Switching mode to %s...", (mode == USB_MODE_MSC) ? "MSC" : "CDC");

    /* 1. Tear down existing stack */
    USBD_Stop(&hUsbDeviceHS);
    USBD_DeInit(&hUsbDeviceHS);

    /* 2. Mode-specific safety actions */
    if (mode == USB_MODE_MSC) {
        LOG_INFO("USB", "Unmounting SD for MSC safe access...");
        // This stops FatFS from trying to talk to the SD while the PC has it
        bsp_sd_card_deinit(); 
    } else {
        LOG_INFO("USB", "Re-initializing SD for engine access...");
        if (bsp_sd_card_is_present()) {
            bsp_sd_card_init(); 
        } else {
            LOG_WARN("USB", "No SD card present after mode switch.");
        }
    }

    /* 3. Re-initialize in new mode */
    current_mode = mode;
    if (USBD_Init(&hUsbDeviceHS, &HS_Desc, DEVICE_HS) != USBD_OK) return;

    if (mode == USB_MODE_MSC) {
        // Mass Storage Class
        USBD_RegisterClass(&hUsbDeviceHS, &USBD_MSC);
        USBD_MSC_RegisterStorage(&hUsbDeviceHS, &USBD_Storage_Interface_fops_HS);
        bsp_led_set_rgb(0, 0, 255); // Blue for MSC (SD Card Active)
    } else {
        // Communication Device Class
        USBD_RegisterClass(&hUsbDeviceHS, &USBD_CDC);
        USBD_CDC_RegisterInterface(&hUsbDeviceHS, &USBD_Interface_fops_HS);
        bsp_led_set_rgb(0, 255, 0); // Green for CDC (Logging Active)
    }

    USBD_Start(&hUsbDeviceHS);
    
    /* 4. Persistence of voltage detector (required on STM32H7 V-cores) */
    HAL_PWREx_EnableUSBVoltageDetector();
}

/**
 * @brief  Returns the active USB mode.
 */
bsp_usb_mode_t bsp_usb_get_mode(void) {
    return current_mode;
}

/**
 * @brief  Input polling logic for button-based mode toggling.
 */
void bsp_usb_tick(void) {
    // Process CDC log buffer flushing
    log_sink_usb_tick();

    // Don't process MENU->MSC switch if disabled (e.g. during .blit game)
    if (!msc_switch_enabled) {
        menu_press_start = 0;
        switching_mode = false;
        return;
    }

    // Read the abstracted button state from the engine
    bool menu_held = (blit_buttons.state & BLIT_BUTTON_MENU);

    if (menu_held) {
        if (menu_press_start == 0) {
            menu_press_start = HAL_GetTick();
        }

        uint32_t duration = HAL_GetTick() - menu_press_start;

        // Transition indicator: Yellow (Warning before switch)
        if (duration > 500 && duration < 2000) {
            bsp_led_set_rgb(255, 255, 0);
        }

        // Long press threshold (2 seconds)
        if (duration >= 2000 && !switching_mode) {
            switching_mode = true;
            bsp_usb_set_mode((current_mode == USB_MODE_CDC) ? USB_MODE_MSC : USB_MODE_CDC);
        }
    } else {
        // Button released
        if (menu_press_start != 0) {
            // Restore appropriate LED color based on current mode
            if (!switching_mode) {
                if (current_mode == USB_MODE_MSC) bsp_led_set_rgb(0, 0, 255);
                else bsp_led_set_rgb(0, 255, 0);
            }
            menu_press_start = 0;
            switching_mode = false;
        }
    }
}

void bsp_usb_set_msc_switch_enabled(bool enabled) {
    msc_switch_enabled = enabled;
    if (!enabled) {
        menu_press_start = 0;
        switching_mode = false;
    }
}
