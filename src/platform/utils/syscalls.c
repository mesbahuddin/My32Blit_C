/**
 * @file      syscalls.c
 * @brief     Minimal System calls implementation for STM32H7
 * @details   Provides C standard library support for printf() and other stdio
 *            functions via UART3 or configurable output.
 */

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/types.h>
#include <time.h>
#include "stm32h7xx_hal.h"

/* Variables -----------------------------------------------------------------*/
extern UART_HandleTypeDef huart3;

char* __env[1] = {0};
char** environ  = __env;

/* Configurable output function for printf() rerouting (UART -> CDC USB) */
typedef int (*putchar_fn_t)(int ch);
static putchar_fn_t s_putchar_fn = NULL;

/* Functions -----------------------------------------------------------------*/

/**
 * @brief   Set the output function used by printf()
 * @param   fn Function pointer to the new output function
 */
void
syscalls_set_putchar(putchar_fn_t fn)
{
    s_putchar_fn = fn;
}

/**
 * @brief   Custom character output function
 * @param   ch Character to output
 * @return  Character that was output
 */
int
__io_putchar(int ch)
{
    if (s_putchar_fn != NULL)
    {
        return s_putchar_fn(ch);
    }

    HAL_UART_Transmit(&huart3, (uint8_t*)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/**
 * @brief   Get character from input (not implemented)
 * @return  Always returns 0
 */
__attribute__((weak)) int
__io_getchar(void)
{
    return 0;
}

__attribute__((weak)) int
_getpid(void)
{
    return 1;
}

__attribute__((weak)) int
_kill(int pid, int sig)
{
    (void)pid;
    (void)sig;
    errno = EINVAL;
    return -1;
}

__attribute__((weak)) void
_exit(int status)
{
    _kill(status, -1);
    while (1) { }
}

__attribute__((weak)) int
_read(int file, char* ptr, int len)
{
    (void)file;
    int data_idx;
    for (data_idx = 0; data_idx < len; data_idx++)
    {
        *ptr++ = __io_getchar();
    }
    return len;
}

__attribute__((weak)) int
_write(int file, char* ptr, int len)
{
    (void)file;
    int data_idx;
    for (data_idx = 0; data_idx < len; data_idx++)
    {
        __io_putchar(*ptr++);
    }
    return len;
}

__attribute__((weak)) int
_close(int file)
{
    (void)file;
    return -1;
}

__attribute__((weak)) int
_fstat(int file, struct stat* st)
{
    (void)file;
    st->st_mode = S_IFCHR;
    return 0;
}

__attribute__((weak)) int
_isatty(int file)
{
    (void)file;
    return 1;
}

__attribute__((weak)) int
_lseek(int file, int ptr, int dir)
{
    (void)file;
    (void)ptr;
    (void)dir;
    return 0;
}

/**
 * @brief   Open file (unsupported)
 */
__attribute__((weak)) int
_open(char* path, int flags, ...)
{
    (void)path;
    (void)flags;
    return -1;
}

__attribute__((weak)) int
_wait(int* status)
{
    (void)status;
    errno = ECHILD;
    return -1;
}

__attribute__((weak)) int
_unlink(char* name)
{
    (void)name;
    errno = ENOENT;
    return -1;
}

__attribute__((weak)) clock_t
_times(struct tms* buf)
{
    (void)buf;
    return 0;
}

__attribute__((weak)) int
_stat(const char* file, struct stat* st)
{
    (void)file;
    st->st_mode = S_IFCHR;
    return 0;
}

__attribute__((weak)) int
_link(char* old, char* new)
{
    (void)old;
    (void)new;
    errno = EMLINK;
    return -1;
}

__attribute__((weak)) int
_fork(void)
{
    errno = EAGAIN;
    return -1;
}

__attribute__((weak)) int
_execve(char* name, char** argv, char** env)
{
    (void)name;
    (void)argv;
    (void)env;
    errno = ENOMEM;
    return -1;
}

/* END OF FILE ----------------------------------------------------------------*/