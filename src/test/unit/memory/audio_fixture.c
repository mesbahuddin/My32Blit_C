#include "engine/audio/audio.h"
#include <string.h>
void *memset(void *p,int v,size_t n){uint8_t*d=p;while(n--)*d++=(uint8_t)v;return p;}
uint32_t audio_prepare(void){
    static const int16_t samples[]={1,2,3};
    blit_audio_init();blit_audio_volume=1234;
    blit_channels[0].wave_buffer_callback=(void (*)(blit_audio_channel_t *))0x90001235;
    blit_channels[0].adsr_phase=BLIT_ADSR_SUSTAIN;
    blit_audio_pcm_push(samples,3);return (uint32_t)blit_audio_pcm_fill();
}
uint32_t audio_reset(void){blit_audio_reset();return (uint32_t)blit_audio_pcm_fill();}
uint32_t audio_state(void){return !blit_channels[0].wave_buffer_callback&&blit_channels[0].adsr_phase==BLIT_ADSR_OFF&&blit_audio_volume==1234;}
