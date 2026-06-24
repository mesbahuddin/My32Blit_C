/**
 * @file    usbd_desc.h
 * @brief   Header for USB Device Descriptors.
 * @details This file provides references to the dynamic descriptors used 
 *          for 32Blit dual-mode USB operation.
 * 
 * @author  Antigravity
 * @date    2026-04-25
 */

#ifndef __USBD_DESC_H__
#define __USBD_DESC_H__

#ifdef __cplusplus
 extern "C" {
#endif

#include "usbd_def.h"

/** @brief Size of the unique serial number string descriptor */
#define  USB_SIZ_STRING_SERIAL       0x1A

/** @brief High-speed descriptor structure used by the USB Device core */
extern USBD_DescriptorsTypeDef HS_Desc;

#ifdef __cplusplus
}
#endif

#endif /* __USBD_DESC_H__ */
