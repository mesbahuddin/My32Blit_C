#include "engine/engine.h"
#include "engine/api_abi.h"
#include <string.h>

blit_input_t blit_input;
static blit_audio_channel_t channels[BLIT_CHANNEL_COUNT];
blit_audio_channel_t *blit_channels;
uint32_t *blit_audio_volume_ptr;
static uint32_t volume;
uint32_t bridge_open_calls, bridge_save_calls, bridge_load_calls, bridge_remove_calls;
uint32_t bridge_output_calls, bridge_exit_calls, bridge_last_slot, bridge_last_vibration, bridge_last_backlight, bridge_last_rgba;
uint32_t bridge_update_result;
uint8_t bridge_payload[8];
uint32_t bridge_diagnostic_calls, bridge_diagnostic_buffer[20];
static bool mock_diagnostics(blit_runtime_diagnostics_t *out,uint32_t bytes){
    ++bridge_diagnostic_calls;if(bytes<sizeof(*out))return false;
    memset(out,0,sizeof(*out));out->version=1;out->bytes=sizeof(*out);out->pcm.fill=123;return true;
}
void *memset(void *p,int v,size_t n){uint8_t *d=p;while(n--)*d++=(uint8_t)v;return p;}
void *memcpy(void *p,const void *s,size_t n){uint8_t*d=p;const uint8_t*b=s;while(n--)*d++=*b++;return p;}
static void *mock_open(const char *path,int mode){(void)path;(void)mode;++bridge_open_calls;return 0;}
static uint8_t *mock_screen(void){return (uint8_t *)0x3000fc00;}
static bool mock_identity(const char *id){return id&&*id;}
static bool mock_save(const void *data,uint32_t size,int slot){(void)data;(void)size;++bridge_save_calls;bridge_last_slot=(uint32_t)slot;return true;}
static bool mock_load(void *data,uint32_t size,int slot){memset(data,0x5a,size);++bridge_load_calls;bridge_last_slot=(uint32_t)slot;return true;}
static bool mock_remove(int slot){++bridge_remove_calls;bridge_last_slot=(uint32_t)slot;return true;}
static bool mock_outputs(float vibration,float backlight,uint32_t rgba){
    union{float f;uint32_t u;}v={vibration},b={backlight};
    bridge_last_vibration=v.u;bridge_last_backlight=b.u;bridge_last_rgba=rgba;++bridge_output_calls;return true;
}
static void mock_exit(bool error){(void)error;++bridge_exit_calls;}
void blit_update_timers(uint32_t time){(void)time;}
void blit_update_tweens(uint32_t time){(void)time;}
void blit_surface_init(blit_surface_t *s,uint8_t *data,blit_pixel_format_t fmt,blit_size_t size){s->data=data;s->format=fmt;s->bounds=size;}
void init(uint32_t time){(void)time;}
int update(uint32_t time){(void)time;return (int)bridge_update_result;}
void render(uint32_t time){(void)time;}
extern bool c_do_init(void);
extern int tick_wrapper(uint32_t time);
uint32_t bridge_setup(uint32_t mode){
    memset(API_TABLE,0,sizeof(*API_TABLE));memset(API_DATA,0,sizeof(*API_DATA));
    API_TABLE->version_major=mode==5?2:1;API_TABLE->version_minor=mode>=7?2:mode?1:0;
    API_TABLE->channels_ptr=channels;API_TABLE->volume_ptr=&volume;API_TABLE->get_screen_data=mock_screen;
    API_TABLE->open_file=mock_open;API_TABLE->exit=mock_exit;
    if(mode){
        API_TABLE->extension_magic=mode==2?0:BLIT_API_EXTENSION_MAGIC;
        API_TABLE->table_bytes=mode==3?156:sizeof(*API_TABLE);
        API_TABLE->capabilities=mode==4?0:BLIT_CAP_SAVES|BLIT_CAP_OUTPUTS;
        API_TABLE->set_save_identity=mock_identity;API_TABLE->save_data=mock_save;
        API_TABLE->load_data=mock_load;API_TABLE->remove_save=mock_remove;API_TABLE->apply_outputs=mock_outputs;
        if(mode==6||mode==8)API_TABLE->table_bytes=192;
        if(mode==7||mode==8)API_TABLE->capabilities|=BLIT_CAP_DIAGNOSTICS;
        API_TABLE->get_diagnostics=mock_diagnostics;
    }else{
        /* Old table bytes beyond its prefix must never be used as pointers. */
        memset((uint8_t *)API_TABLE+116,0xa5,140);
    }
    return c_do_init();
}
uint32_t bridge_save(uint32_t slot){return blit_save_data(bridge_payload,sizeof(bridge_payload),(int)slot);}
uint32_t bridge_load(uint32_t slot){return blit_load_data(bridge_payload,sizeof(bridge_payload),(int)slot);}
uint32_t bridge_remove(uint32_t slot){return blit_remove_save((int)slot);}
uint32_t bridge_tick(uint32_t state){
    blit_vibration=.6f;blit_backlight=.4f;blit_LED=(blit_pen_t){7,8,9,255};
    API_DATA->buttons_state=state;API_DATA->vibration=.9f;
    return (uint32_t)tick_wrapper(10);
}
uint32_t bridge_caps(uint32_t caps){return blit_api_has_capability(caps);}
uint32_t bridge_diagnostics(uint32_t bytes){
    memset(bridge_diagnostic_buffer,0xa5,sizeof(bridge_diagnostic_buffer));
    return blit_get_runtime_diagnostics((blit_runtime_diagnostics_t*)bridge_diagnostic_buffer,bytes);
}

uint32_t bridge_optional_calls(void) {
    blit_display_flip();blit_watchdog_kick();blit_log_tick();blit_input_tick();
    blit_menu_toggle();blit_menu_tick();blit_audio_pcm_push(0,0);
    return blit_cache_file("missing",0)==-1 && !blit_menu_active() && !blit_audio_pcm_fill();
}
