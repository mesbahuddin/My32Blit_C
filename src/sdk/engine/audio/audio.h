#ifndef BLIT_AUDIO_H
#define BLIT_AUDIO_H

#include <stdint.h>
#include <stdbool.h>

#define BLIT_CHANNEL_COUNT 8
#define BLIT_SAMPLE_RATE 22050

extern uint32_t *blit_audio_volume_ptr;
#define blit_audio_volume (*blit_audio_volume_ptr)

typedef enum blit_waveform_t {
    BLIT_WAVEFORM_NOISE     = 128,
    BLIT_WAVEFORM_SQUARE    = 64,
    BLIT_WAVEFORM_SAW       = 32,
    BLIT_WAVEFORM_TRIANGLE  = 16,
    BLIT_WAVEFORM_SINE      = 8,
    BLIT_WAVEFORM_WAVE      = 1
} blit_waveform_t;

typedef enum blit_adsr_phase_t {
    BLIT_ADSR_ATTACK,
    BLIT_ADSR_DECAY,
    BLIT_ADSR_SUSTAIN,
    BLIT_ADSR_RELEASE,
    BLIT_ADSR_OFF
} blit_adsr_phase_t;

typedef struct blit_audio_channel_t {
    uint8_t   waveforms;
    uint16_t  frequency;
    uint16_t  volume;

    uint16_t  attack_ms;
    uint16_t  decay_ms;
    uint16_t  sustain;
    uint16_t  release_ms;
    uint16_t  pulse_width;
    int16_t   noise;

    uint32_t  waveform_offset;

    int32_t   filter_last_sample;
    bool      filter_enable;
    uint16_t  filter_cutoff_frequency;

    uint32_t  adsr_frame;
    uint32_t  adsr_end_frame;
    uint32_t  adsr;
    int32_t   adsr_step;
    uint8_t   adsr_phase;

    uint8_t   wave_buf_pos;
    int16_t   wave_buffer[64];

    void *user_data;
    void (*wave_buffer_callback)(struct blit_audio_channel_t *channel);
} blit_audio_channel_t;

// --- Sample Support ---
typedef struct {
    const int16_t *data;
    uint32_t length;
} blit_audio_sample_t;

extern blit_audio_channel_t *blit_channels;
void blit_audio_init(void);
#ifndef BLIT_APP_BUILD
void blit_audio_reset(void);
#endif

// Sample playback functions removed for firmware layout compatibility
void blit_audio_channel_trigger_attack(blit_audio_channel_t *c);
void blit_audio_channel_trigger_decay(blit_audio_channel_t *c);
void blit_audio_channel_trigger_sustain(blit_audio_channel_t *c);
void blit_audio_channel_trigger_release(blit_audio_channel_t *c);
void blit_audio_channel_off(blit_audio_channel_t *c);

uint16_t blit_get_audio_frame(void);
bool blit_is_audio_playing(void);
void blit_audio_render_buffer(uint16_t *buffer, uint32_t samples);
void blit_audio_set_volume(float volume);

/* P6: game-PCM ring (22050 Hz mono 16-bit). The SDL shim pushes
 * SDLPoP's mixed audio; the TIM6 ISR pops it inside blit_get_audio_frame. */
void blit_audio_pcm_push(const int16_t *samples, int count);
int  blit_audio_pcm_fill(void);

#endif // BLIT_AUDIO_H
