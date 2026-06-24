/**
 * @file    usbd_conf.h
 * @brief   General configuration file for USB Device library.
 * @details This file provides constants and memory mapping for the ST USB 
 *          middleware. It defines buffer sizes and binds standard C 
 *          allocation functions to the library.
 * 
 * @author  Antigravity
 * @date    2026-04-25
 */

#ifndef __USBD_CONF__H__
#define __USBD_CONF__H__

#ifdef __cplusplus
 extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stm32h7xx_hal.h"

/* Middleware Configuration Constants */
#define USBD_MAX_NUM_INTERFACES     2U   ///< Support for CDC (requires 2) or MSC (requires 1)
#define USBD_MAX_NUM_CONFIGURATION  1U
#define USBD_MAX_STR_DESC_SIZ       512U ///< Max size of unicode string descriptors
#define USBD_DEBUG_LEVEL            0U
#define USBD_LPM_ENABLED            0U   ///< Link Power Management (Disabled)
#define USBD_SELF_POWERED           1U   ///< 32Blit is self-powered (Battery)

/* Hardware Instance IDs */
#define DEVICE_FS                   0
#define DEVICE_HS                   1    ///< We use High Speed OTG Core

/* Memory Management Aliases */
#define USBD_malloc                 malloc
#define USBD_free                   free
#define USBD_memset                 memset
#define USBD_memcpy                 memcpy
#define USBD_Delay                  HAL_Delay

#ifdef __cplusplus
}
#endif

#endif /* __USBD_CONF__H__ */
