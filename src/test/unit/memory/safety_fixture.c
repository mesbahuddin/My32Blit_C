#include "engine/app_manager.h"
#include "engine/audio/audio.h"
#include "launcher_menu.h"
#include "flash_storage.h"
uint32_t safety_ipsr, safety_app_mode;
blit_app_t blit_launcher_app, safety_game;
blit_audio_channel_t safety_channels[BLIT_CHANNEL_COUNT];
blit_audio_channel_t *blit_channels = safety_channels;
const blit_app_t *blit_app_manager_get_app(void) {
    return safety_app_mode == 1 ? &blit_launcher_app : safety_app_mode == 2 ? &safety_game : 0;
}
uint32_t safety_begin(void) { return flash_storage_begin(); }
uint32_t safety_end(void) { flash_storage_end(); return 0; }
uint32_t safety_callback(uint32_t address) {
    safety_channels[0].wave_buffer_callback = (void (*)(blit_audio_channel_t *))address;
    return 0;
}
