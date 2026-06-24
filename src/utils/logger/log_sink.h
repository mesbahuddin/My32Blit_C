/**
 * @file    log_sink.h
 * @brief   Logging sink interface.
 */

#ifndef LOG_SINK_H
#define LOG_SINK_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    bool (*write)(const char* buf, size_t len); /**< Write function pointer */
    void (*flush)(void);                        /**< Flush function pointer */
} log_sink_t;

void log_sink_register(const log_sink_t* sink);
void log_sink_write_all(const char* buf, size_t len);
void log_sink_flush_all(void);

/* Concrete sink registrators */
void log_sink_uart_register(void);
void log_sink_usb_register(void);
void log_sink_usb_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* LOG_SINK_H */