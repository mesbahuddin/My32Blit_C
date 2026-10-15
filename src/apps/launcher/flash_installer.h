#ifndef FLASH_INSTALLER_H
#define FLASH_INSTALLER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @file flash_installer.h
 * @brief Utilities for installing .blit files to external flash
 */

/**
 * @brief  Installs a .blit file from SD card to QSPI flash, applying relocations.
 * @param  filename: Path to the .blit file on SD card
 * @param  flash_offset: Physical offset in QSPI flash to write to
 * @return true if successful
 */
/* Read-only preflight; validates image CRC and relocation/header bounds. */
bool flash_validate_from_sd(const char *filename, uint32_t flash_offset);

bool flash_install_from_sd(const char *filename, uint32_t flash_offset);

#endif // FLASH_INSTALLER_H
