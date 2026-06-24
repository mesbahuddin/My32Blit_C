#ifndef USBD_CDC_IF_H
#define USBD_CDC_IF_H

#include "usbd_cdc.h"

#define APP_RX_DATA_SIZE  2048
#define APP_TX_DATA_SIZE  2048

extern USBD_CDC_ItfTypeDef USBD_Interface_fops_HS;

/**
 * @brief Transmit data over USB CDC
 * @return USBD_OK, USBD_BUSY, or USBD_FAIL
 */
uint8_t bsp_usb_cdc_transmit(uint8_t* Buf, uint16_t Len);

#endif
