/**
 * @file    log_sink_uart.c
 * @brief   UART sink implementation for logging output
 * @details Provides USART3-based logging output for the 32Blit RetroGo console.
 *          Uses blocking transmit for simplicity and reliability.
 */

#include "log_sink.h"
#include "core/usart.h"

static bool
uart_write(const char* buf, size_t len)
{
    HAL_StatusTypeDef status = HAL_UART_Transmit(&huart3, (uint8_t*)buf, len, 100);
    return (status == HAL_OK);
}

static void
uart_flush(void)
{
    /* UART has no buffer to flush */
}

static const log_sink_t k_sink_uart = {
    .write = uart_write,
    .flush = uart_flush,
};

void
log_sink_uart_register(void)
{
    log_sink_register(&k_sink_uart);
}

/* END OF FILE ----------------------------------------------------------------*/