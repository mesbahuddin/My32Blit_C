#include "usbd_cdc_if.h"
#include "logger/logger.h"
#include <string.h>

// Buffers for USB data
uint8_t UserRxBufferHS[APP_RX_DATA_SIZE];
uint8_t UserTxBufferHS[APP_TX_DATA_SIZE];

extern USBD_HandleTypeDef hUsbDeviceHS;

static int8_t CDC_Init_HS(void);
static int8_t CDC_DeInit_HS(void);
static int8_t CDC_Control_HS(uint8_t cmd, uint8_t* pbuf, uint16_t length);
static int8_t CDC_Receive_HS(uint8_t* pbuf, uint32_t *Len);

USBD_CDC_ItfTypeDef USBD_Interface_fops_HS = {
    CDC_Init_HS,
    CDC_DeInit_HS,
    CDC_Control_HS,
    CDC_Receive_HS,
    NULL
};

static int8_t CDC_Init_HS(void) {
    USBD_CDC_SetTxBuffer(&hUsbDeviceHS, UserTxBufferHS, 0);
    USBD_CDC_SetRxBuffer(&hUsbDeviceHS, UserRxBufferHS);
    return (USBD_OK);
}

static int8_t CDC_DeInit_HS(void) {
    return (USBD_OK);
}

static int8_t CDC_Control_HS(uint8_t cmd, uint8_t* pbuf, uint16_t length) {
    (void)length;
    switch(cmd) {
        case CDC_SEND_ENCAPSULATED_COMMAND: break;
        case CDC_GET_ENCAPSULATED_RESPONSE: break;
        case CDC_SET_COMM_FEATURE: break;
        case CDC_GET_COMM_FEATURE: break;
        case CDC_CLEAR_COMM_FEATURE: break;
        case CDC_SET_LINE_CODING: break;
        case CDC_GET_LINE_CODING: 
            pbuf[0] = (uint8_t)(115200);
            pbuf[1] = (uint8_t)(115200 >> 8);
            pbuf[2] = (uint8_t)(115200 >> 16);
            pbuf[3] = (uint8_t)(115200 >> 24);
            pbuf[4] = 0; // stop bits (1)
            pbuf[5] = 0; // parity (none)
            pbuf[6] = 8; // bDataBits (8)
            break;
        case CDC_SET_CONTROL_LINE_STATE: break;
        case CDC_SEND_BREAK: break;
        default: break;
    }
    return (USBD_OK);
}

static int8_t CDC_Receive_HS(uint8_t* pbuf, uint32_t *Len) {
    (void)pbuf;
    (void)Len;
    USBD_CDC_ReceivePacket(&hUsbDeviceHS);
    return (USBD_OK);
}

uint8_t bsp_usb_cdc_transmit(uint8_t* Buf, uint16_t Len) {
    uint8_t result = USBD_OK;
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceHS.pClassData;
    if (!hcdc) return USBD_FAIL;
    if (hcdc->TxState != 0) return USBD_BUSY;
    
    if (Len > APP_TX_DATA_SIZE) {
        Len = APP_TX_DATA_SIZE;
    }
    
    memcpy(UserTxBufferHS, Buf, Len);
    USBD_CDC_SetTxBuffer(&hUsbDeviceHS, UserTxBufferHS, Len);
    result = USBD_CDC_TransmitPacket(&hUsbDeviceHS);
    return result;
}
