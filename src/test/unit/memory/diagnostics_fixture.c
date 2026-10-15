#include "engine/diagnostics.h"
#include "engine/audio/audio.h"
#include <malloc.h>
#include <string.h>
int memory_test_errno;
int *__errno(void) { return &memory_test_errno; }
void *memset(void *p,int v,size_t n){uint8_t*d=p;while(n--)*d++=(uint8_t)v;return p;}
float expf(float x){(void)x;return 1.0f;} /* synth filters are inactive here */
uint32_t diagnostic_buffer[20];
uint32_t diagnostic_malloc_calls;
static int16_t samples[5000];
extern void *_sbrk(int increment);
extern void *__wrap_malloc(size_t size);
extern void *__wrap_calloc(size_t count,size_t size);
extern void *__wrap_realloc(void *p,size_t size);
void *__real_malloc(size_t size){++diagnostic_malloc_calls;return size&&size<=64?(void*)0x24003000:0;}
void *__real_calloc(size_t count,size_t size){return count&&size&&count<=64/size?__real_malloc(count*size):0;}
void *__real_realloc(void *p,size_t size){(void)p;return __real_malloc(size);}
struct mallinfo mallinfo(void){struct mallinfo i={0};i.uordblks=123;i.fordblks=456;return i;}
uint32_t diagnostic_start(void){blit_audio_reset();blit_audio_volume=1234;return 1;}
uint32_t diagnostic_snapshot(uint32_t bytes){
    memset(diagnostic_buffer,0xa5,sizeof(diagnostic_buffer));
    return blit_get_runtime_diagnostics((blit_runtime_diagnostics_t*)diagnostic_buffer,bytes);
}
uint32_t diagnostic_adjust(uint32_t amount){return (uint32_t)_sbrk((int)amount);}
uint32_t diagnostic_request(uint32_t kind){
    switch(kind){
    case 0:return __wrap_malloc(65)==0;
    case 1:return __wrap_calloc(2,65)==0;
    case 2:return __wrap_realloc((void*)0x24003000,128)==0;
    case 3:return __wrap_malloc(0)==0;
    case 4:return __wrap_realloc((void*)0x24003000,0)==0;
    case 5:return __wrap_calloc(0,16)==0;
    default:return __wrap_malloc(64)!=0;
    }
}
uint32_t diagnostic_push(uint32_t count){blit_audio_pcm_push(samples,count>5000?5000:(int)count);return blit_audio_pcm_fill();}
uint32_t diagnostic_tick(uint32_t count){while(count--)blit_get_audio_frame();return blit_audio_pcm_fill();}
