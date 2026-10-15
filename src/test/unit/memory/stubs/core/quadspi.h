#pragma once
#include <stddef.h>
#include <stdint.h>
#define QSPI_FLASH_ADDRESS 0x90000000u
#define QSPI_FLASH_SECTOR_SIZE 65536u
typedef int HAL_StatusTypeDef;
#define HAL_OK 0
HAL_StatusTypeDef qspi_sector_erase(uint32_t);
HAL_StatusTypeDef qspi_write_buffer(size_t, const uint8_t *, size_t);

#define QSPI_FLASH_TOTAL_SIZE (32u * 1024u * 1024u)
HAL_StatusTypeDef qspi_read_buffer(size_t, uint8_t *, size_t);
int is_qspi_memorymapped(void);
HAL_StatusTypeDef qspi_enable_memorymapped_mode(void);
HAL_StatusTypeDef qspi_disable_memorymapped_mode(void);
