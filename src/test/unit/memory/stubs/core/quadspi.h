#pragma once
#include <stddef.h>
#include <stdint.h>
#define QSPI_FLASH_ADDRESS 0x90000000u
#define QSPI_FLASH_SECTOR_SIZE 65536u
typedef int HAL_StatusTypeDef;
#define HAL_OK 0
HAL_StatusTypeDef qspi_sector_erase(uint32_t);
HAL_StatusTypeDef qspi_write_buffer(size_t, const uint8_t *, size_t);
