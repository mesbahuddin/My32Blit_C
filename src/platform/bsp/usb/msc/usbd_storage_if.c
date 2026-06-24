#include "usbd_storage_if.h"
#include "diskio.h"
#include "logger/logger.h"

#define STORAGE_LUN_NBR                  1
#define STORAGE_BLK_SIZ                  512

// Inquiry Data (36 bytes)
const uint8_t STORAGE_Inquirydata_HS[] = {
    0x00, 0x80, 0x02, 0x02, (36 - 5), 0x00, 0x00, 0x00,
    'S', 'T', 'M', ' ', ' ', ' ', ' ', ' ', // Manufacturer
    '3', '2', 'B', 'l', 'i', 't', ' ', 'S', // Product
    'D', ' ', ' ', ' ', ' ', ' ', ' ', ' ',
    '0', '.', '0' ,'1'                      // Version
};

static int8_t STORAGE_Init_HS(uint8_t lun);
static int8_t STORAGE_GetCapacity_HS(uint8_t lun, uint32_t *block_num, uint16_t *block_size);
static int8_t STORAGE_IsReady_HS(uint8_t lun);
static int8_t STORAGE_IsWriteProtected_HS(uint8_t lun);
static int8_t STORAGE_Read_HS(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len);
static int8_t STORAGE_Write_HS(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len);
static int8_t STORAGE_GetMaxLun_HS(void);

USBD_StorageTypeDef USBD_Storage_Interface_fops_HS = {
    STORAGE_Init_HS,
    STORAGE_GetCapacity_HS,
    STORAGE_IsReady_HS,
    STORAGE_IsWriteProtected_HS,
    STORAGE_Read_HS,
    STORAGE_Write_HS,
    STORAGE_GetMaxLun_HS,
    (int8_t *)STORAGE_Inquirydata_HS
};

static int8_t STORAGE_Init_HS(uint8_t lun) {
    if (disk_initialize(lun) == RES_OK) {
        return (USBD_OK);
    }
    return (USBD_FAIL);
}

static int8_t STORAGE_GetCapacity_HS(uint8_t lun, uint32_t *block_num, uint16_t *block_size) {
    (void)lun;
    DWORD sectorCount = 0;
    WORD sectorSize = 0;

    if (disk_ioctl(0, GET_SECTOR_SIZE, &sectorSize) == RES_OK) {
        if (disk_ioctl(0, GET_SECTOR_COUNT, &sectorCount) == RES_OK) {
            *block_num  = sectorCount;
            *block_size = sectorSize;
            return (USBD_OK);
        }
    }
    return (USBD_FAIL);
}

static int8_t STORAGE_IsReady_HS(uint8_t lun) {
    (void)lun;
    return USBD_OK;
}

static int8_t STORAGE_IsWriteProtected_HS(uint8_t lun) {
    (void)lun;
    return USBD_OK; // Not write protected
}

static int8_t STORAGE_Read_HS(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len) {
    if (disk_read(lun, buf, blk_addr, blk_len) != RES_OK) {
        return -1;
    }
    return USBD_OK;
}

static int8_t STORAGE_Write_HS(uint8_t lun, uint8_t *buf, uint32_t blk_addr, uint16_t blk_len) {
    if (disk_write(lun, buf, blk_addr, blk_len) != RES_OK) {
        return -1;
    }
    return USBD_OK;
}

static int8_t STORAGE_GetMaxLun_HS(void) {
    return (STORAGE_LUN_NBR - 1);
}
