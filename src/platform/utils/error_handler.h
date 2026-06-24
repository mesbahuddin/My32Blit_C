/**
 * @file      error_handler.h
 * @brief     Centralized error handling declarations for STM32H7xx firmware
 */

#ifndef ERROR_HANDLER_H
#define ERROR_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief   Error handler function called when critical errors occur
 * @param   file Pointer to the source file name
 * @param   line Line number in source file
 */
void _Error_Handler(const char* file, int line);

/**
 * @brief   Macro for calling the error handler with automatic file/line info
 */
#define Error_Handler() _Error_Handler(__FILE__, __LINE__)

#ifdef __cplusplus
}
#endif

#endif /* ERROR_HANDLER_H */