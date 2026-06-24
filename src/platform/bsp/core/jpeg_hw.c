/*
 * jpeg_hw.c
 *
 * Hardware-accelerated JPEG decoding for STM32H7.
 * CLONED FROM OFFICIAL 32BLIT SDK (32blit-stm32/Src/jpeg.cpp)
 */
#include "jpeg_hw.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_jpeg.h"
#include "jpeg_utils.h"
#include "engine/file.h"
#include "logger/logger.h"
#include "ff.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TAG "JPEG_HW"

static bool jpeg_tables_initialised = false;
static JPEG_HandleTypeDef hjpeg;
#define JPEG_MAX_BLOCK_LEN 768
static uint8_t jpeg_dec_block[JPEG_MAX_BLOCK_LEN];

static const uint8_t *jpeg_in_buf = NULL;
static uint8_t *jpeg_out_buf = NULL;
static uint32_t jpeg_in_len = 0, jpeg_in_off = 0;
static FIL *jpeg_in_file = NULL;
static uint32_t jpeg_out_block = 0;
static JPEG_YCbCrToRGB_Convert_Function jpeg_conv_func = NULL;

static blit_surface_t *jpeg_out_surface_ref = NULL;

void HAL_JPEG_InfoReadyCallback(JPEG_HandleTypeDef *hjpeg, JPEG_ConfTypeDef *pInfo) {
    (void)hjpeg;
    if(pInfo->ImageWidth * pInfo->ImageHeight != 0) {
        uint32_t out_len = pInfo->ImageWidth * pInfo->ImageHeight * 3;
        jpeg_out_buf = malloc(out_len);
        if (jpeg_out_surface_ref && jpeg_out_buf) {
            // Use the standard init function to bind all internal function pointers (pgf, etc)
            blit_surface_init(jpeg_out_surface_ref, jpeg_out_buf, BLIT_FORMAT_RGB, 
                             blit_size_init(pInfo->ImageWidth, pInfo->ImageHeight));
            LOG_INFO(TAG, "Hardware JPEG Info: %dx%d allocated.", (int)pInfo->ImageWidth, (int)pInfo->ImageHeight);
        } else {
            LOG_ERROR(TAG, "Failed to allocate memory for JPEG (%ld bytes)", out_len);
        }
    }

    uint32_t num_mcus;
    JPEG_GetDecodeColorConvertFunc(pInfo, &jpeg_conv_func, &num_mcus);
}

void HAL_JPEG_GetDataCallback(JPEG_HandleTypeDef *hjpeg, uint32_t NbDecodedData) {
    jpeg_in_off += NbDecodedData;

    if(jpeg_in_file) {
        UINT read;
        // Explicitly seek to the expected offset to match official SDK behavior
        f_lseek(jpeg_in_file, jpeg_in_off);
        f_read(jpeg_in_file, (void *)jpeg_in_buf, 1024, &read);
        jpeg_in_len = read;
        HAL_JPEG_ConfigInputBuffer(hjpeg, (uint8_t *)jpeg_in_buf, jpeg_in_len);
    } else if(jpeg_in_off < jpeg_in_len) {
        HAL_JPEG_ConfigInputBuffer(hjpeg, (uint8_t *)jpeg_in_buf + jpeg_in_off, jpeg_in_len - jpeg_in_off);
    }
}

void HAL_JPEG_DataReadyCallback(JPEG_HandleTypeDef *hjpeg, uint8_t *pDataOut, uint32_t OutDataLength) {
    uint32_t conv_count;
    // Official SDK uses jpeg_dec_block as the source
    jpeg_out_block += jpeg_conv_func(jpeg_dec_block, jpeg_out_buf, jpeg_out_block, OutDataLength, &conv_count);
}

void blit_jpeg_init(void) {
    if(!jpeg_tables_initialised) {
        JPEG_InitColorTables();
        jpeg_tables_initialised = true;
    }
    __HAL_RCC_JPEG_CLK_ENABLE();
    hjpeg.Instance = JPEG;
    HAL_JPEG_Init(&hjpeg);
}

bool blit_jpeg_decode_buffer(const uint8_t *ptr, uint32_t len, blit_surface_t *out_surface) {
    blit_jpeg_init();

    jpeg_out_surface_ref = out_surface;
    jpeg_in_buf = ptr;
    jpeg_in_len = len;
    jpeg_in_off = 0;
    jpeg_in_file = NULL;
    jpeg_out_block = 0;

    // Safety: Clean/Invalidate cache if using RAM_D2
    SCB_CleanDCache_by_Addr((uint32_t *)ptr, len);

    HAL_StatusTypeDef status = HAL_JPEG_Decode(&hjpeg, (uint8_t *)ptr, len, jpeg_dec_block, JPEG_MAX_BLOCK_LEN, 0xFFFFFFFF);

    if(status != HAL_OK) return false;

    JPEG_ConfTypeDef conf;
    HAL_JPEG_GetInfo(&hjpeg, &conf);
    HAL_JPEG_DeInit(&hjpeg);

    // Clean cache for the output: Flush CPU pixels to physical RAM for display
    uint32_t out_len = conf.ImageWidth * conf.ImageHeight * 3;
    SCB_CleanDCache_by_Addr((uint32_t *)out_surface->data, (out_len + 31) & ~31);

    return true;
}

bool blit_jpeg_decode_file(const char *path, blit_surface_t *out_surface) {
    FIL file;
    if (f_open(&file, path, FA_READ) != FR_OK) return false;

    blit_jpeg_init();

    jpeg_in_file = &file;
    jpeg_out_surface_ref = out_surface;
    
    // Tiny 1KB streaming window
    static uint8_t stream_buf[1024];
    jpeg_in_buf = stream_buf;
    
    UINT read;
    f_read(&file, stream_buf, 1024, &read);
    jpeg_in_len = read;
    jpeg_in_off = 0;
    jpeg_out_block = 0;

    HAL_StatusTypeDef status = HAL_JPEG_Decode(&hjpeg, (uint8_t *)jpeg_in_buf, jpeg_in_len, jpeg_dec_block, JPEG_MAX_BLOCK_LEN, 0xFFFFFFFF);

    f_close(&file);
    jpeg_in_file = NULL;

    if(status != HAL_OK) return false;

    JPEG_ConfTypeDef conf;
    HAL_JPEG_GetInfo(&hjpeg, &conf);
    HAL_JPEG_DeInit(&hjpeg);

    // Clean cache for the output: Flush CPU pixels to physical RAM for display
    uint32_t out_len = conf.ImageWidth * conf.ImageHeight * 3;
    SCB_CleanDCache_by_Addr((uint32_t *)out_surface->data, (out_len + 31) & ~31);

    return true;
}
