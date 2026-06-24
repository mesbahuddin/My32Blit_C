/**
 * @file    log_sink_usb.c
 * @brief   Logger sink for USB Virtual COM Port (CDC).
 * @details Implements a non-blocking log sink using a circular ring buffer
 *          to prevent stalling during rapid print sequences.
 * 
 * @author  Antigravity
 * @date    2026-06-04
 */

#include "log_sink.h"
#include "usb_manager.h"
#include "usbd_cdc_if.h"
#include "stm32h7xx_hal.h"
#include "usbd_core.h"
#include "usbd_cdc.h"
#include <string.h>

#define RING_BUFFER_SIZE 4096

static char s_ring_buffer[RING_BUFFER_SIZE];
static volatile uint32_t s_ring_head = 0;
static volatile uint32_t s_ring_tail = 0;

/**
 * @brief  Internal writer callback for the logger system.
 * @param  buf Pointer to character buffer.
 * @param  len Length of data to write.
 * @return Always returns true to prevent logger stalling.
 */
static bool usb_write(const char* buf, size_t len) {
    if (bsp_usb_get_mode() == USB_MODE_CDC) {
        uint32_t primask = __get_PRIMASK();
        __disable_irq();

        for (size_t i = 0; i < len; i++) {
            uint32_t next_head = (s_ring_head + 1) % RING_BUFFER_SIZE;
            if (next_head != s_ring_tail) {
                s_ring_buffer[s_ring_head] = buf[i];
                s_ring_head = next_head;
            } else {
                // Buffer full: drop remaining characters
                break;
            }
        }

        if (!primask) {
            __enable_irq();
        }
    }
    return true;
}

/**
 * @brief  Ticks the USB logging transmission, draining the ring buffer.
 */
void log_sink_usb_tick(void) {
    if (bsp_usb_get_mode() != USB_MODE_CDC) {
        s_ring_head = 0;
        s_ring_tail = 0;
        return;
    }

    extern USBD_HandleTypeDef hUsbDeviceHS;
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceHS.pClassData;
    if (!hcdc) {
        return;
    }

    if (hcdc->TxState == 0) {
        uint32_t head = s_ring_head;
        uint32_t tail = s_ring_tail;
        if (head != tail) {
            static char tx_temp_buf[256];
            uint32_t len = 0;

            while (tail != head && len < sizeof(tx_temp_buf)) {
                tx_temp_buf[len++] = s_ring_buffer[tail];
                tail = (tail + 1) % RING_BUFFER_SIZE;
            }

            uint32_t primask = __get_PRIMASK();
            __disable_irq();
            s_ring_tail = tail;
            if (!primask) {
                __enable_irq();
            }

            bsp_usb_cdc_transmit((uint8_t*)tx_temp_buf, (uint16_t)len);
        }
    }
}

/** @brief USB Sink Definition */
static const log_sink_t s_usb_sink = {
    .write = usb_write,
    .flush = NULL // CDC is stream-based and managed by log_sink_usb_tick
};

/**
 * @brief  Registers the USB CDC sink with the central logging system.
 */
void log_sink_usb_register(void) {
    log_sink_register(&s_usb_sink);
}