#include "diskio.h"

/* Link to our SD SPI driver functions */
extern DSTATUS SD_disk_initialize(BYTE pdrv);
extern DSTATUS SD_disk_status(BYTE pdrv);
extern DRESULT SD_disk_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count);
extern DRESULT SD_disk_write(BYTE pdrv, const BYTE* buff, DWORD sector, UINT count);
extern DRESULT SD_disk_ioctl(BYTE pdrv, BYTE cmd, void* buff);

DSTATUS disk_status(BYTE pdrv) {
    return SD_disk_status(pdrv);
}

DSTATUS disk_initialize(BYTE pdrv) {
    return SD_disk_initialize(pdrv);
}

DRESULT disk_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count) {
    return SD_disk_read(pdrv, buff, sector, count);
}

DRESULT disk_write(BYTE pdrv, const BYTE* buff, DWORD sector, UINT count) {
    return SD_disk_write(pdrv, buff, sector, count);
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void* buff) {
    return SD_disk_ioctl(pdrv, cmd, buff);
}

/* This is called by FatFS to get the current time */
/* The weak version in diskio.c is overridden by our implementation in sd_card.c */
