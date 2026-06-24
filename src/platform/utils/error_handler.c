/**
 * @file      error_handler.c
 * @brief     Centralized error handling for STM32H7xx firmware
 * @details   Provides error handling for HAL library and custom functions.
 */

#include "error_handler.h"

/**
 * @brief   Error handler for STM32H7xx microcontroller
 * @details This function is called whenever an error condition occurs
 *          in the system. Currently hangs the CPU for debugging purposes.
 * @param   file Source file where error occurred
 * @param   line Line number in source file where error occurred
 */
void
_Error_Handler(const char* file, int line)
{
    (void)file;
    (void)line;

    while (1)
    {
        /* Hang */
    }
}

/* END OF FILE ----------------------------------------------------------------*/