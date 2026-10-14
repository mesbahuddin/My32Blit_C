#pragma once
#include <stdint.h>
typedef unsigned int UINT;
typedef int FRESULT;
typedef struct { uint32_t position, size; } FIL;
#define FR_OK 0
#define FA_READ 1
#define f_size(file) ((file)->size)
FRESULT f_open(FIL *, const char *, int);
FRESULT f_read(FIL *, void *, UINT, UINT *);
FRESULT f_lseek(FIL *, uint32_t);
FRESULT f_close(FIL *);
