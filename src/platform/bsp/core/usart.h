/**
 * @file    usart.h
 * @brief   USART3 driver for 32Blit RetroGo handheld console
 * @details Provides UART communication interface using USART3 peripheral.
 *
 * Configuration:
 * - USART3 on PC10 (TX) and PC11 (RX)
 * - Baud rate: 115200
 */

#ifndef __USART_H__
#define __USART_H__

#include "stm32h7xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Initialize USART3 UART peripheral
 * @details Configures USART3 with 115200 baud, 8 data bits, 1 stop bit, no parity
 * @return  None
 */
void bsp_usart_init(void);
void debug_uart_putc(char c);
void debug_uart_puts(const char *s);

extern UART_HandleTypeDef huart3; /**< USART3 UART handle */

#ifdef __cplusplus
}
#endif

#endif /* __USART_H__ */