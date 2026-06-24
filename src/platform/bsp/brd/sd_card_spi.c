#include "diskio.h"
#include "stm32h7xx_hal.h"
#include "bsp_config.h"
#include "logger/logger.h"
#include <string.h>

#define TAG "SD_SPI"

/* Card type flags (CardType) */
#define CT_MMC		0x01		/* MMC ver 3 */
#define CT_SD1		0x02		/* SD ver 1 */
#define CT_SD2		0x04		/* SD ver 2 */
#define CT_SDC		(CT_SD1|CT_SD2)	/* SD */
#define CT_BLOCK	0x08		/* Block addressing */

/* Definitions for SD/MMC command */
#define CMD0	(0)			/* GO_IDLE_STATE */
#define CMD1	(1)			/* SEND_OP_COND (MMC) */
#define ACMD41	(0x80+41)	/* SEND_OP_COND (SDC) */
#define CMD8	(8)			/* SEND_IF_COND */
#define CMD9	(9)			/* SEND_CSD */
#define CMD10	(10)		/* SEND_CID */
#define CMD12	(12)		/* STOP_TRANSMISSION */
#define ACMD13	(0x80+13)	/* SD_STATUS (SDC) */
#define CMD16	(16)		/* SET_BLOCKLEN */
#define CMD17	(17)		/* READ_SINGLE_BLOCK */
#define CMD18	(18)		/* READ_MULTIPLE_BLOCK */
#define CMD23	(23)		/* SET_BLOCK_COUNT (MMC) */
#define ACMD23	(0x80+23)	/* SET_WR_BLK_ERASE_COUNT (SDC) */
#define CMD24	(24)		/* WRITE_BLOCK */
#define CMD25	(25)		/* WRITE_MULTIPLE_BLOCK */
#define CMD32	(32)		/* ERASE_ER_BLK_START */
#define CMD33	(33)		/* ERASE_ER_BLK_END */
#define CMD38	(38)		/* ERASE */
#define CMD55	(55)		/* APP_CMD */
#define CMD58	(58)		/* READ_OCR */

/* SPI handler declared in core/spi.c */
extern SPI_HandleTypeDef hspi1;
extern void bsp_spi1_init(void);
#define SPI_TIMEOUT 1000

static volatile DSTATUS Stat = STA_NOINIT;	/* Physical drive status */
static BYTE CardType;			/* Card type flags */

/* Transmit/Receive a byte via SPI (Manual Register Access for H7 stability) */
static BYTE xchg_spi(BYTE dat) {
    SPI_TypeDef *spi = SPI1;
    spi->CR2 = 1;
    spi->CR1 |= SPI_CR1_SPE;
    spi->CR1 |= SPI_CR1_CSTART;
    while(!(spi->SR & SPI_FLAG_TXP));
    *((__IO uint8_t *)&spi->TXDR) = dat;
    while(!(spi->SR & (SPI_FLAG_RXWNE | SPI_FLAG_FRLVL)));
    BYTE res = *((__IO uint8_t *)&spi->RXDR);
    while(!(spi->SR & SPI_FLAG_EOT));
    spi->IFCR |= SPI_IFCR_EOTC | SPI_IFCR_TXTFC;
    spi->CR1 &= ~SPI_CR1_SPE;
    return res;
}

/* SPI Control Functions */
static void select(void) {
    HAL_GPIO_WritePin(SD_SPI1_CS_GPIO_Port, SD_SPI1_CS_Pin, GPIO_PIN_RESET);
}

static void deselect(void) {
    HAL_GPIO_WritePin(SD_SPI1_CS_GPIO_Port, SD_SPI1_CS_Pin, GPIO_PIN_SET);
    xchg_spi(0xFF); // Clock out a dummy byte to release MISO
}

static void delay_us(uint32_t us) {
    uint32_t count = us * 80;
    while (count--) {
        __asm__ volatile("nop");
    }
}

/* Wait for card ready */
static int wait_ready(void) {
    BYTE res;
    uint32_t timeout = 500000;
    do {
        res = xchg_spi(0xFF);
    } while (res != 0xFF && --timeout);
    return (res == 0xFF) ? 1 : 0;
}

/* Send a command packet to SD card (Requires CS already LOW) */
static BYTE send_cmd(BYTE cmd, DWORD arg) {
    BYTE n, res;

    /* Wait for card ready */
    if (cmd != CMD12) {
        if (!wait_ready()) return 0xFF;
    }

    /* Send command packet */
    xchg_spi(0x40 | (cmd & 0x3F));
    xchg_spi((BYTE)(arg >> 24));
    xchg_spi((BYTE)(arg >> 16));
    xchg_spi((BYTE)(arg >> 8));
    xchg_spi((BYTE)arg);
    n = 0x01;
    if (cmd == CMD0) n = 0x95;
    if (cmd == CMD8) n = 0x87;
    xchg_spi(n);

    /* Receive command response */
    if (cmd == CMD12) xchg_spi(0xFF);
    n = 10;
    do {
        res = xchg_spi(0xFF);
    } while ((res & 0x80) && --n);

    return res;
}

/* Send ACMD sequence */
static BYTE send_acmd(BYTE cmd, DWORD arg) {
    BYTE res = send_cmd(CMD55, 0);
    if (res > 1) return res;
    return send_cmd(cmd, arg);
}

static void SPI_Start(SPI_TypeDef *spi, uint16_t len) {
    spi->CR2 = len;
    uint32_t cr1 = spi->CR1 | SPI_CR1_SPE;
    spi->CR1 = cr1; // enable
    spi->CR1 = cr1 | SPI_CR1_CSTART; // start
}

static void SPI_End(SPI_TypeDef *spi) {
    spi->IFCR |= SPI_IFCR_EOTC | SPI_IFCR_TXTFC;
    spi->CR1 &= ~SPI_CR1_SPE; // disable
}

/* Receive a data packet from SD card */
static int rcvr_datablock(BYTE *buff, UINT btr) {
    BYTE token;
    uint32_t timeout = 500000;

    do {							/* Wait for data packet in timeout of 500ms */
        token = xchg_spi(0xFF);
    } while (token == 0xFF && --timeout);

    if (token != 0xFE) {
        LOG_ERROR(TAG, "Data token error: 0x%02X", token);
        return 0;
    }

    if (btr > 16) {
        SPI_TypeDef *spi = SPI1;
        SPI_Start(spi, btr + 2);

        uint8_t *end_ptr = buff + btr;

        // Fill the 16-byte FIFO
        for (int i = 0; i < 4; i++) {
            *((__IO uint32_t *)&spi->TXDR) = 0xFFFFFFFF;
        }

        while (1) {
            if (spi->SR & SPI_FLAG_RXWNE) {
                uint32_t data = *((__IO uint32_t *)&spi->RXDR);
                memcpy(buff, &data, 4);
                buff += 4;

                if (buff != end_ptr) {
                    *((__IO uint32_t *)&spi->TXDR) = 0xFFFFFFFF; // Refill TX
                } else {
                    break;
                }
            }
        }

        // Get CRC
        volatile uint16_t *txdr16 = (volatile uint16_t *)(volatile void *)&spi->TXDR;
        volatile uint16_t *rxdr16 = (volatile uint16_t *)(volatile void *)&spi->RXDR;
        *txdr16 = 0xFFFF;
        while (!(spi->SR & SPI_SR_RXPLVL_1));
        uint16_t crc = *rxdr16;
        (void)crc;

        while (!(spi->SR & SPI_FLAG_EOT)); // Wait for end

        SPI_End(spi);
    } else {
        do {
            *buff++ = xchg_spi(0xFF);
        } while (--btr);
        xchg_spi(0xFF); // Discard CRC
        xchg_spi(0xFF);
    }

    return 1;
}

/* Send a data packet to SD card */
static int xmit_datablock(const BYTE *buff, BYTE token) {
    BYTE resp;
    UINT i;

    if (!wait_ready()) return 0;

    xchg_spi(token);					/* Xmit data token */
    if (token != 0xFD) {	/* Is data token */
        SPI_TypeDef *spi = SPI1;
        const int len = 512;
        SPI_Start(spi, len);

        const uint8_t *end_ptr = buff + len;

        // Fill the 16-byte FIFO
        for (int i = 0; i < 4; i++) {
            uint32_t data;
            memcpy(&data, buff, 4);
            buff += 4;
            *((__IO uint32_t *)&spi->TXDR) = data;
        }

        while (buff != end_ptr) {
            if (spi->SR & SPI_FLAG_TXP) {
                uint32_t data;
                memcpy(&data, buff, 4);
                buff += 4;
                *((__IO uint32_t *)&spi->TXDR) = data;
            }
        }

        while (!(spi->SR & SPI_FLAG_EOT)); // Wait for end

        SPI_End(spi);

        xchg_spi(0xFF);					/* CRC (Dummy) */
        xchg_spi(0xFF);

        i = 64;
        do {
            resp = xchg_spi(0xFF);			/* Receive data response */
            if ((resp & 0x1F) == 0x05) break;
        } while (--i);

        while (xchg_spi(0xFF) == 0); // Wait for card to finish programming

        if ((resp & 0x1F) != 0x05)		/* If not accepted, return with error */
            return 0;
    }

    return 1;
}

/* Initialize Disk Drive */
DSTATUS SD_disk_initialize(BYTE pdrv) {
    BYTE n, cmd, ty, ocr[4];

    if (pdrv) return STA_NOINIT;
    if (Stat & STA_NODISK) return Stat;

    LOG_INFO(TAG, "Initializing SD card via SPI1 (Stage 1)...");
    bsp_spi1_init();
    
    deselect();
    for (n = 20; n; n--) xchg_spi(0xFF);

    ty = 0;
    select();
    LOG_INFO(TAG, "Sending CMD0 (GO_IDLE)...");
    if (send_cmd(CMD0, 0) == 1) {
        LOG_INFO(TAG, "CMD0 Success. Sending CMD8...");
        if (send_cmd(CMD8, 0x1AA) == 1) {
            for (n = 0; n < 4; n++) ocr[n] = xchg_spi(0xFF);
            if (ocr[2] == 0x01 && ocr[3] == 0xAA) {
                LOG_INFO(TAG, "SDv2 detected. Waiting for init...");
                uint32_t timeout_ms = 1000;
                while (timeout_ms && send_acmd(41, 1UL << 30) != 0) {
                    delay_us(1000);
                    timeout_ms--;
                }
                if (timeout_ms && send_cmd(CMD58, 0) == 0) {
                    for (n = 0; n < 4; n++) ocr[n] = xchg_spi(0xFF);
                    ty = (ocr[0] & 0x40) ? CT_SD2 | CT_BLOCK : CT_SD2;
                }
            }
        } else {
            LOG_INFO(TAG, "SDv1/MMC detected. Waiting for init...");
            if (send_acmd(41, 0) <= 1) {
                ty = CT_SD1; cmd = ACMD41;
            } else {
                ty = CT_MMC; cmd = CMD1;
            }
            uint32_t timeout_ms = 1000;
            while (timeout_ms && send_cmd(cmd, 0) != 0) {
                delay_us(1000);
                timeout_ms--;
            }
            if (!timeout_ms || send_cmd(CMD16, 512) != 0)
                ty = 0;
        }
    } else {
        LOG_INFO(TAG, "CMD0 Failed (No response)");
    }

    CardType = ty;
    deselect();

    if (ty) {
        LOG_INFO(TAG, "SD Init Success. Type: %d", ty);
        Stat &= ~STA_NOINIT;
        /* Increase SPI speed to a safer 15MHz */
        hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
        HAL_SPI_Init(&hspi1);
    } else {
        LOG_INFO(TAG, "SD Init Failed.");
        Stat |= STA_NOINIT;
    }

    return Stat;
}

DSTATUS SD_disk_status(BYTE pdrv) {
    if (pdrv) return STA_NOINIT;
    return Stat;
}

DRESULT SD_disk_read(BYTE pdrv, BYTE *buff, DWORD sector, UINT count) {
    if (pdrv || !count) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (!(CardType & CT_BLOCK)) sector *= 512;

    select();
    if (count == 1) {
        BYTE res = send_cmd(CMD17, sector);
        if (res == 0) {
            if (rcvr_datablock(buff, 512))
                count = 0;
        } else {
            LOG_ERROR(TAG, "CMD17 failed: %d", res);
        }
    } else {
        if (send_cmd(CMD18, sector) == 0) {
            do {
                if (!rcvr_datablock(buff, 512)) break;
                buff += 512;
            } while (--count);
            send_cmd(CMD12, 0);
        }
    }
    deselect();

    return count ? RES_ERROR : RES_OK;
}

DRESULT SD_disk_write(BYTE pdrv, const BYTE *buff, DWORD sector, UINT count) {
    if (pdrv || !count) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;
    if (Stat & STA_PROTECT) return RES_WRPRT;

    if (!(CardType & CT_BLOCK)) sector *= 512;

    select();
    if (count == 1) {
        if ((send_cmd(CMD24, sector) == 0) && xmit_datablock(buff, 0xFE))
            count = 0;
    } else {
        if (CardType & CT_SDC) send_acmd(23, count);
        if (send_cmd(CMD25, sector) == 0) {
            do {
                if (!xmit_datablock(buff, 0xFC)) break;
                buff += 512;
            } while (--count);
            if (!xmit_datablock(0, 0xFD)) count = 1;
        }
    }
    deselect();

    return count ? RES_ERROR : RES_OK;
}

DRESULT SD_disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    DRESULT res;
    BYTE n, csd[16], *ptr = (BYTE*)buff;
    DWORD csize;

    if (pdrv) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    res = RES_ERROR;
    select();
    switch (cmd) {
        case CTRL_SYNC:
            if (wait_ready()) res = RES_OK;
            break;

        case GET_SECTOR_COUNT:
            if ((send_cmd(CMD9, 0) == 0) && rcvr_datablock(csd, 16)) {
                if ((csd[0] >> 6) == 1) {
                    csize = csd[9] + ((WORD)csd[8] << 8) + ((DWORD)(csd[7] & 63) << 16) + 1;
                    *(DWORD*)buff = csize << 10;
                } else {
                    n = (csd[5] & 15) + ((csd[10] & 128) >> 7) + ((csd[9] & 3) << 1) + 2;
                    csize = (csd[8] >> 6) + ((WORD)csd[7] << 2) + ((WORD)(csd[6] & 3) << 10) + 1;
                    *(DWORD*)buff = csize << (n - 9);
                }
                res = RES_OK;
            }
            break;

        case GET_SECTOR_SIZE:
            *(WORD*)buff = 512;
            res = RES_OK;
            break;

        case GET_BLOCK_SIZE:
            if (CardType & CT_SD2) {
                if ((send_acmd(13, 0) == 0) && rcvr_datablock(csd, 16)) {
                    for (n = 64; n; n--) xchg_spi(0xFF);
                    *(DWORD*)buff = 16UL << (csd[10] >> 4);
                    res = RES_OK;
                }
            } else {
                if ((send_cmd(CMD9, 0) == 0) && rcvr_datablock(csd, 16)) {
                    if (CardType & CT_SD1) {
                        *(DWORD*)buff = (((csd[10] & 63) << 1) + ((WORD)(csd[11] & 128) >> 7) + 1) << ((csd[13] >> 6) - 1);
                    } else {
                        *(DWORD*)buff = ((WORD)((csd[10] & 124) >> 2) + 1) * (((csd[11] & 3) << 3) + ((csd[11] & 224) >> 5) + 1);
                    }
                    res = RES_OK;
                }
            }
            break;

        case MMC_GET_TYPE:
            *ptr = CardType;
            res = RES_OK;
            break;

        case MMC_GET_CSD:
            if (send_cmd(CMD9, 0) == 0 && rcvr_datablock(ptr, 16)) res = RES_OK;
            break;

        case MMC_GET_CID:
            if (send_cmd(CMD10, 0) == 0 && rcvr_datablock(ptr, 16)) res = RES_OK;
            break;

        case MMC_GET_OCR:
            if (send_cmd(CMD58, 0) == 0) {
                for (n = 0; n < 4; n++) *ptr++ = xchg_spi(0xFF);
                res = RES_OK;
            }
            break;

        case MMC_GET_SDSTAT:
            if (send_acmd(13, 0) == 0 && rcvr_datablock(ptr, 64)) res = RES_OK;
            break;

        default:
            res = RES_PARERR;
    }
    deselect();

    return res;
}
