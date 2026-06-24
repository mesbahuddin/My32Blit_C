#ifndef BSP_SD_CARD_H
#define BSP_SD_CARD_H

#include "ff.h"
#include <stdbool.h>

/**
 * @brief Initialize the SD card and mount the filesystem
 */
bool bsp_sd_card_init(void);

/**
 * @brief Unmount the filesystem and prepare for safe ejection/USB access.
 */
void bsp_sd_card_deinit(void);

/**
 * @brief Check if a card is physically present
 */
bool bsp_sd_card_is_present(void);

/**
 * @brief Check if the filesystem is mounted
 */
bool bsp_sd_card_is_mounted(void);

/**
 * @brief Get the last mount result
 */
FRESULT bsp_sd_card_get_last_result(void);

#endif // BSP_SD_CARD_H
