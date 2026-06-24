/**
 * @file    sd_card.c
 * @brief   SD Card and FatFS initialization for 32Blit.
 * @details Implements the bridge between physical SD card detection, 
 *          SPI-based communication, and the FatFS middleware. 
 *          Provides high-level status and initialization routines.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "brd/sd_card.h"
#include "stm32h7xx_hal.h"
#include "bsp_config.h"
#include "logger/logger.h"

#define TAG "SD"

/* --- Internal State --- */
static FATFS _fs;                         ///< FatFS filesystem object
static bool _mounted = false;             ///< Mount status flag
static FRESULT _last_res = FR_NOT_READY;  ///< Last reported FatFS result

/**
 * @brief  Initialize the SD card and mount the filesystem.
 * @return true if mount succeeded, false otherwise.
 */
bool bsp_sd_card_init(void) {
    if (!bsp_sd_card_is_present()) {
        LOG_ERROR(TAG, "SD Card not present");
        _last_res = FR_NOT_READY;
        return false;
    }

    // Attempt to mount the card immediately (1 = Force mount)
    _last_res = f_mount(&_fs, "", 1);
    if (_last_res == FR_OK) {
        LOG_INFO(TAG, "SD Card mounted successfully");
        _mounted = true;
        return true;
    }
    
    LOG_ERROR(TAG, "SD Card mount failed: %d", _last_res);
    _mounted = false;
    return false;
}

void bsp_sd_card_deinit(void) {
    if (!_mounted) return;
    
    LOG_INFO(TAG, "Unmounting SD Card...");
    f_mount(NULL, "", 0); // NULL unmounts the volume
    _mounted = false;
}

/**
 * @brief  Check if the SD card is physically inserted.
 * @return true if present, false if ejected.
 * @note   On 32Blit hardware, the SD_DETECT pin is active HIGH.
 */
bool bsp_sd_card_is_present(void) {
    return HAL_GPIO_ReadPin(SD_DETECT_GPIO_Port, SD_DETECT_Pin) == GPIO_PIN_SET;
}

/**
 * @brief  Returns the logical mount status.
 */
bool bsp_sd_card_is_mounted(void) {
    return _mounted;
}

/**
 * @brief  Returns the last FatFS error code for debugging.
 */
FRESULT bsp_sd_card_get_last_result(void) {
    return _last_res;
}

/**
 * @brief  FatFS requirement: Get current system time for file timestamps.
 * @return DWORD encoded FatFS time.
 */
DWORD get_fattime(void) {
    /* Return a fixed timestamp as we currently lack an RTC driver. 
     * Snapshot: 2026-04-25 12:00:00 */
    return ((DWORD)(2026 - 1980) << 25) /* Year */
         | ((DWORD)4 << 21)             /* Month */
         | ((DWORD)25 << 16)            /* Day */
         | ((DWORD)12 << 11)            /* Hour */
         | ((DWORD)0 << 5)              /* Minute */
         | ((DWORD)0 >> 1);             /* Second */
}
