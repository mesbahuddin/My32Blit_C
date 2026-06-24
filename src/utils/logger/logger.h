/**
 * @file    logger.h
 * @brief   Lightweight logging API inspired by spdlog but custom & minimal
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Log levels ------------------------------------------------------------ */
typedef enum
{
    LOG_LEVEL_TRACE = 0, /**< Verbose debugging information */
    LOG_LEVEL_DEBUG,     /**< Debug information for developers */
    LOG_LEVEL_INFO,      /**< General information messages */
    LOG_LEVEL_WARN,      /**< Warning conditions that should be investigated */
    LOG_LEVEL_ERROR,     /**< Error conditions that need attention */
    LOG_LEVEL_COUNT      /**< Number of log levels */
} log_level_t;

/* Function prototypes ------------------------------------------------- */
void log_init(void);
void log_set_level(log_level_t level);
log_level_t log_get_level(void);

__attribute__((format(printf, 3, 4))) void log_message(log_level_t level, const char* category, const char* fmt, ...);

/* Public macros -------------------------------------------------------- */
#define LOG_TRACE(cat, fmt, ...) \
    log_message(LOG_LEVEL_TRACE, cat, fmt, ##__VA_ARGS__)

#define LOG_DEBUG(cat, fmt, ...) \
    log_message(LOG_LEVEL_DEBUG, cat, fmt, ##__VA_ARGS__)

#define LOG_INFO(cat, fmt, ...) \
    log_message(LOG_LEVEL_INFO, cat, fmt, ##__VA_ARGS__)

#define LOG_WARN(cat, fmt, ...) \
    log_message(LOG_LEVEL_WARN, cat, fmt, ##__VA_ARGS__)

#define LOG_ERROR(cat, fmt, ...) \
    log_message(LOG_LEVEL_ERROR, cat, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* LOGGER_H */