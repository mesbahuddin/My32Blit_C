/*
 * jpeg_utils_conf.h
 *
 * This file contains additional configuration options that customize the
 * JPEG HW configuration for My32Blit_C.
 */

#ifndef  __JPEG_UTILS_CONF_H__
#define  __JPEG_UTILS_CONF_H__

#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_jpeg.h"

/* RGB Color format definition for JPEG encoding/Decoding : Should not be modified */
#define JPEG_ARGB8888            0
#define JPEG_RGB888              1
#define JPEG_RGB565              2

/* Enable Decoding */
#define USE_JPEG_DECODER         1
#define USE_JPEG_ENCODER         0

/* 32Blit uses RGB888 as intermediate format for JPEG */
#define JPEG_RGB_FORMAT          JPEG_RGB888
#define JPEG_SWAP_RB             0

#endif /* __JPEG_UTILS_CONF_H__ */
