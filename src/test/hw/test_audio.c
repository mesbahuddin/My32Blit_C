#include "test_audio.h"
#include "engine/audio/audio.h"
#include "logger/logger.h"

void test_audio_init(void) {
    LOG_INFO("TEST", "Initializing Audio Test...");
    
    // Setup channel 0 for a basic square wave
    blit_audio_channel_t *c = &blit_channels[0];
    c->waveforms = BLIT_WAVEFORM_SQUARE;
    c->frequency = 440; // A4
    c->volume = 0x8000; // 50%
    c->attack_ms = 50;
    c->decay_ms = 100;
    c->sustain = 0x8000;
    c->release_ms = 300;
    c->pulse_width = 0x7fff; // 50% duty
    
    LOG_INFO("TEST", "Audio Test Ready. Call test_audio_play_note() to trigger.");
}

void test_audio_play_note(void) {
    LOG_INFO("TEST", "Triggering Note...");
    blit_audio_channel_trigger_attack(&blit_channels[0]);
}
