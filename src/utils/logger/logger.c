/**
 * @file    logger.c
 * @brief   Core logger implementation for 32Blit RetroGo console
 * @details Implements the main logging functionality with support for multiple
 *          output sinks and configurable log levels.
 */

#include "logger.h"
#include "log_sink.h"
#ifndef BLIT_APP_BUILD
#include "stm32h7xx_hal.h"
#else
#include <stdint.h>
#endif
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define MAX_LOG_MESSAGE_LEN 256
#define MAX_LOG_SINKS       4

/* Private variables ---------------------------------------------------------*/
static log_sink_t* s_sinks[MAX_LOG_SINKS] = {0};
static size_t      s_sink_count           = 0;
static log_level_t s_current_level        = LOG_LEVEL_INFO;

/* Private function prototypes -----------------------------------------------*/
static void format_timestamp(char* buffer, uint32_t tick);

/**
 * @brief   Format timestamp as [HH:MM:SS.mmm]
 * @param   buffer Buffer to store timestamp (20 chars)
 * @param   tick Current HAL tick count
 */
static void
format_timestamp(char* buffer, uint32_t tick)
{
    uint32_t total_ms     = tick;
    uint32_t hours        = total_ms / 3600000;
    uint32_t minutes      = (total_ms % 3600000) / 60000;
    uint32_t seconds      = (total_ms % 60000) / 1000;
    uint32_t milliseconds = total_ms % 1000;

    snprintf(buffer, 20, "[%02lu:%02lu:%02lu.%03lu]", (unsigned long)hours, (unsigned long)minutes,
             (unsigned long)seconds, (unsigned long)milliseconds);
}

/**
 * @brief   Register a new log sink
 * @param   sink Pointer to sink structure
 */
void
log_sink_register(const log_sink_t* sink)
{
    if (s_sink_count < MAX_LOG_SINKS && sink != NULL)
    {
        s_sinks[s_sink_count++] = (log_sink_t*)sink;
    }
}

/**
 * @brief   Write message to all registered sinks
 * @param   buf Message buffer
 * @param   len Message length
 */
void
log_sink_write_all(const char* buf, size_t len)
{
    for (size_t i = 0; i < s_sink_count; i++)
    {
        if (s_sinks[i]->write != NULL)
        {
            s_sinks[i]->write(buf, len);
        }
    }
}

/**
 * @brief   Flush all registered sinks
 */
void
log_sink_flush_all(void)
{
    for (size_t i = 0; i < s_sink_count; i++)
    {
        if (s_sinks[i]->flush != NULL)
        {
            s_sinks[i]->flush();
        }
    }
}

/**
 * @brief   Initialize the logging system
 */
void
log_init(void)
{
#ifndef BLIT_APP_BUILD
    /* Register UART sink by default */
    log_sink_uart_register();
    
    /* Register USB sink for dual-interface logging parity */
    log_sink_usb_register();
#endif
}

/**
 * @brief   Set the current log level
 * @param   level Minimum log level to display
 */
void
log_set_level(log_level_t level)
{
    if (level < LOG_LEVEL_COUNT)
    {
        s_current_level = level;
    }
}

/**
 * @brief   Get the current log level
 * @return  Current log level setting
 */
log_level_t
log_get_level(void)
{
    return s_current_level;
}

/**
 * @brief   Internal log message function
 * @param   level Log level (severity)
 * @param   category Message category
 * @param   fmt Format string
 */
void
log_message(log_level_t level, const char* category, const char* fmt, ...)
{
    if (level < s_current_level)
    {
        return;
    }

    char    buffer[MAX_LOG_MESSAGE_LEN] = {0};
    va_list args;

    /* Format timestamp */
    char timestamp[20] = {0};
#ifndef BLIT_APP_BUILD
    format_timestamp(timestamp, HAL_GetTick());
#else
    format_timestamp(timestamp, 0); // Games don't have direct HAL access
#endif

    /* Format message */
    va_start(args, fmt);
    int len = snprintf(buffer, MAX_LOG_MESSAGE_LEN, "%s %s: ", timestamp, category);

    if (len > 0 && len < MAX_LOG_MESSAGE_LEN)
    {
        const char* level_str = "?????";
        switch (level)
        {
            case LOG_LEVEL_TRACE: level_str = "TRACE"; break;
            case LOG_LEVEL_DEBUG: level_str = "DEBUG"; break;
            case LOG_LEVEL_INFO:  level_str = "INFO "; break;
            case LOG_LEVEL_WARN:  level_str = "WARN "; break;
            case LOG_LEVEL_ERROR: level_str = "ERROR"; break;
            default: break;
        }

        len += snprintf(buffer + len, MAX_LOG_MESSAGE_LEN - len, "[%s] ", level_str);
        len += vsnprintf(buffer + len, MAX_LOG_MESSAGE_LEN - len, fmt, args);

        /* Ensure room for newline and null terminator */
        if (len >= MAX_LOG_MESSAGE_LEN - 1)
        {
            len = MAX_LOG_MESSAGE_LEN - 2;
        }
        buffer[len++] = '\n';
        buffer[len]   = '\0';

#ifdef BLIT_APP_BUILD
        extern void blit_debug(const char *message);
        blit_debug(buffer);
#else
        log_sink_write_all(buffer, len);
        log_sink_flush_all();
#endif
    }

    va_end(args);
}

/* END OF FILE ----------------------------------------------------------------*/