#pragma once
#include <stdint.h>
typedef unsigned int UINT;
typedef int FRESULT;
typedef struct { uint32_t position, size, kind; } FIL;
#define FR_OK 0
#define FA_READ 1
#define f_size(file) ((file)->size)
FRESULT f_open(FIL *, const char *, int);
FRESULT f_read(FIL *, void *, UINT, UINT *);
FRESULT f_lseek(FIL *, uint32_t);
FRESULT f_close(FIL *);

#define FR_NO_FILE 4
#define FR_NO_PATH 5
#define FR_EXIST 8
#define FA_WRITE 2
#define FA_CREATE_ALWAYS 8
FRESULT f_write(FIL *, const void *, UINT, UINT *);
FRESULT f_unlink(const char *);
FRESULT f_mkdir(const char *);
