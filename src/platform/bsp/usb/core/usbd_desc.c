/**
 * @file    usbd_desc.c
 * @brief   USB Device Descriptors and String Handlers.
 * @details This file implements the dynamic descriptor logic required for 
 *          dual-mode operation. Depending on the active mode (CDC or MSC), 
 *          it returns different Product IDs (PID) and product strings to 
 *          ensure the host PC recognizes the device correctly without 
 *          manual driver intervention.
 * 
 *          Unique serial numbers are generated from the STM32H7 hardware UID.
 * 
 * @author  Antigravity
 * @date    2026-04-25
 */

#include "usbd_core.h"
#include "usbd_desc.h"
#include "usbd_conf.h"
#include "usb_manager.h"

/* USB Standard Device IDs */
#define USBD_VID                     1155  ///< STMicroelectronics Vendor ID
#define USBD_LANGID_STRING           1033  ///< English (United States)

/* MSC Specific Identifiers */
#define USBD_MSC_PID_HS              22314 ///< MSC Product ID
#define USBD_MSC_PRODUCT_STRING_HS   "32Blit Mass Storage"

/* CDC Specific Identifiers */
#define USBD_CDC_PID_HS              22336 ///< CDC Product ID
#define USBD_CDC_PRODUCT_STRING_HS   "32Blit CDC"

#define USBD_MANUFACTURER_STRING     "STMicroelectronics"

/* Internal Helpers */
static void Get_SerialNum(void);
static void IntToUnicode(uint32_t value, uint8_t * pbuf, uint8_t len);

/* Forward Declarations for Descriptor Callbacks */
uint8_t * USBD_HS_DeviceDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_LangIDStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_ManufacturerStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_ProductStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_SerialStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_ConfigStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);
uint8_t * USBD_HS_InterfaceStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length);

/**
 * @brief USB Device descriptor callbacks.
 * These are called by the middleware to fetch identity data.
 */
USBD_DescriptorsTypeDef HS_Desc = {
    USBD_HS_DeviceDescriptor,
    USBD_HS_LangIDStrDescriptor,
    USBD_HS_ManufacturerStrDescriptor,
    USBD_HS_ProductStrDescriptor,
    USBD_HS_SerialStrDescriptor,
    USBD_HS_ConfigStrDescriptor,
    USBD_HS_InterfaceStrDescriptor,
};

/** @brief Static Device Descriptor for MSC Mode */
__ALIGN_BEGIN uint8_t USBD_MSC_HS_DeviceDesc[USB_LEN_DEV_DESC] __ALIGN_END = {
    0x12,                       /* bLength */
    USB_DESC_TYPE_DEVICE,       /* bDescriptorType */
    0x00, 0x02,                 /* bcdUSB 2.0 */
    0x00,                       /* bDeviceClass */
    0x00,                       /* bDeviceSubClass */
    0x00,                       /* bDeviceProtocol */
    USB_MAX_EP0_SIZE,           /* bMaxPacketSize */
    LOBYTE(USBD_VID), HIBYTE(USBD_VID),
    LOBYTE(USBD_MSC_PID_HS), HIBYTE(USBD_MSC_PID_HS),
    0x00, 0x02,                 /* bcdDevice 2.0 */
    USBD_IDX_MFC_STR,           /* Index of manufacturer string */
    USBD_IDX_PRODUCT_STR,       /* Index of product string */
    USBD_IDX_SERIAL_STR,        /* Index of serial number string */
    USBD_MAX_NUM_CONFIGURATION  /* bNumConfigurations */
};

/** @brief Static Device Descriptor for CDC Mode (using IAD for composite support) */
__ALIGN_BEGIN uint8_t USBD_CDC_HS_DeviceDesc[USB_LEN_DEV_DESC] __ALIGN_END = {
    0x12,                       /* bLength */
    USB_DESC_TYPE_DEVICE,       /* bDescriptorType */
    0x00, 0x02,                 /* bcdUSB 2.0 */
    0x02,                       /* bDeviceClass: CDC */
    0x00,                       /* bDeviceSubClass */
    0x00,                       /* bDeviceProtocol */
    USB_MAX_EP0_SIZE,           /* bMaxPacketSize */
    LOBYTE(USBD_VID), HIBYTE(USBD_VID),
    LOBYTE(USBD_CDC_PID_HS), HIBYTE(USBD_CDC_PID_HS),
    0x00, 0x02,                 /* bcdDevice 2.0 */
    USBD_IDX_MFC_STR,           /* Index of manufacturer string */
    USBD_IDX_PRODUCT_STR,       /* Index of product string */
    USBD_IDX_SERIAL_STR,        /* Index of serial number string */
    USBD_MAX_NUM_CONFIGURATION  /* bNumConfigurations */
};

/** @brief Supported Language IDs */
__ALIGN_BEGIN uint8_t USBD_LangIDDesc[USB_LEN_LANGID_STR_DESC] __ALIGN_END = {
    USB_LEN_LANGID_STR_DESC,
    USB_DESC_TYPE_STRING,
    LOBYTE(USBD_LANGID_STRING),
    HIBYTE(USBD_LANGID_STRING)
};

/* Global string buffer used for descriptor assembly */
__ALIGN_BEGIN uint8_t USBD_StrDesc[USBD_MAX_STR_DESC_SIZ] __ALIGN_END;
__ALIGN_BEGIN uint8_t USBD_StringSerial[USB_SIZ_STRING_SERIAL] __ALIGN_END = {
    USB_SIZ_STRING_SERIAL,
    USB_DESC_TYPE_STRING,
};

/**
 * @brief  Returns the device descriptor based on current mode.
 */
uint8_t * USBD_HS_DeviceDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    if (bsp_usb_get_mode() == USB_MODE_MSC) {
        *length = sizeof(USBD_MSC_HS_DeviceDesc);
        return USBD_MSC_HS_DeviceDesc;
    } else {
        *length = sizeof(USBD_CDC_HS_DeviceDesc);
        return USBD_CDC_HS_DeviceDesc;
    }
}

/** @brief Returns Language ID descriptor */
uint8_t * USBD_HS_LangIDStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    *length = sizeof(USBD_LangIDDesc);
    return USBD_LangIDDesc;
}

/** @brief Returns Product String descriptor (Dynamic) */
uint8_t * USBD_HS_ProductStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    const char* prod = (bsp_usb_get_mode() == USB_MODE_MSC) ? USBD_MSC_PRODUCT_STRING_HS : USBD_CDC_PRODUCT_STRING_HS;
    USBD_GetString((uint8_t *)prod, USBD_StrDesc, length);
    return USBD_StrDesc;
}

/** @brief Returns Manufacturer String descriptor */
uint8_t * USBD_HS_ManufacturerStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    USBD_GetString((uint8_t *)USBD_MANUFACTURER_STRING, USBD_StrDesc, length);
    return USBD_StrDesc;
}

/** @brief Returns Serial Number String descriptor (Generated from Hardware UID) */
uint8_t * USBD_HS_SerialStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    *length = USB_SIZ_STRING_SERIAL;
    Get_SerialNum();
    return USBD_StringSerial;
}

/** @brief Returns Configuration String descriptor */
uint8_t * USBD_HS_ConfigStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    const char* conf = (bsp_usb_get_mode() == USB_MODE_MSC) ? "MSC Config" : "CDC Config";
    USBD_GetString((uint8_t *)conf, USBD_StrDesc, length);
    return USBD_StrDesc;
}

/** @brief Returns Interface String descriptor */
uint8_t * USBD_HS_InterfaceStrDescriptor(USBD_SpeedTypeDef speed, uint16_t *length) {
    UNUSED(speed);
    const char* itf = (bsp_usb_get_mode() == USB_MODE_MSC) ? "MSC Interface" : "CDC Interface";
    USBD_GetString((uint8_t *)itf, USBD_StrDesc, length);
    return USBD_StrDesc;
}

/* STM32H7 Unique Device ID (UID) Register Addresses */
#define DEVICE_ID1 (0x1FF1E800) 
#define DEVICE_ID2 (0x1FF1E804)
#define DEVICE_ID3 (0x1FF1E808)

/**
 * @brief  Constructs a unique serial number string from hardware UID.
 */
static void Get_SerialNum(void) {
    uint32_t deviceserial0, deviceserial1, deviceserial2;
    deviceserial0 = *(uint32_t *) DEVICE_ID1;
    deviceserial1 = *(uint32_t *) DEVICE_ID2;
    deviceserial2 = *(uint32_t *) DEVICE_ID3;
    deviceserial0 += deviceserial2;
    if (deviceserial0 != 0) {
        IntToUnicode(deviceserial0, &USBD_StringSerial[2], 8);
        IntToUnicode(deviceserial1, &USBD_StringSerial[18], 4);
    }
}

/**
 * @brief  Converts integer to unicode string.
 */
static void IntToUnicode(uint32_t value, uint8_t * pbuf, uint8_t len) {
    uint8_t idx = 0;
    for (idx = 0; idx < len; idx++) {
        if (((value >> 28)) < 0xA) {
            pbuf[2 * idx] = (value >> 28) + '0';
        } else {
            pbuf[2 * idx] = (value >> 28) + 'A' - 10;
        }
        value = value << 4;
        pbuf[2 * idx + 1] = 0;
    }
}
