/**
 * @file    audio.c
 * @brief   Software audio synthesizer and mixer for 32Blit.
 * @details Implements a multi-channel subtractive/FM synthesizer with 
 *          ADSR envelope control, multiple waveforms (Sine, Square, 
 *          Saw, Triangle, Noise), and filter support. 
 *          
 *          The mixer runs at a fixed sample rate (usually 22050Hz or 44100Hz) 
 *          and provides normalized 16-bit PCM output.
 * 
 * @author  Antigravity
 * @date    2026-04-24
 */

#include "audio.h"
#include "engine/diagnostics.h"
#include <math.h>
#include <string.h>
#ifndef BLIT_APP_BUILD
#include "stm32h7xx_hal.h"   /* __get_PRIMASK/__disable_irq (P6 pcm ring) */
#endif

#define BLIT_PI 3.14159265358979323846f

/* --- Global Audio State --- */
static uint32_t internal_volume = 0;
uint32_t *blit_audio_volume_ptr = &internal_volume;
static blit_audio_channel_t internal_channels[BLIT_CHANNEL_COUNT];
blit_audio_channel_t *blit_channels = internal_channels;

/**
 * @brief  Initialize the audio subsystem.
 */
void blit_audio_init(void) {
    blit_audio_volume = 0xFFFF; // 100% default volume
    for (int i = 0; i < BLIT_CHANNEL_COUNT; i++) {
        memset(&blit_channels[i], 0, sizeof(blit_audio_channel_t));
        blit_channels[i].adsr_phase = BLIT_ADSR_OFF;
        blit_channels[i].pulse_width = 0x8000; // 50% duty cycle for square waves
    }
}

/* --- Internal Noise PRNG (Xorshift) --- */
static uint32_t prng_xorshift_state = 0x32B71700;

/* P6: game-PCM ring. The SDL shim pushes 22050 Hz mono 16-bit samples
 * (downsampled from SDLPoP's 44100 Hz stereo callback); the TIM6 ISR pops
 * one per blit_get_audio_frame(). Single producer (app context) / single
 * consumer (ISR); the producer and diagnostic snapshot briefly mask IRQs.
 * FIRMWARE BUILD ONLY: the standalone app's own copy of this file would
 * clash with the api_bridge wrappers, so the ring lives here and the app
 * pushes through the API (api_pcm_push). */
#ifndef BLIT_APP_BUILD
#define PCM_RING_SIZE 4096
static int16_t pcm_ring[PCM_RING_SIZE];
static volatile uint32_t pcm_head = 0;   /* write (app) */
static volatile uint32_t pcm_tail = 0;   /* read (ISR) */
static uint32_t pcm_peak, pcm_pushed, pcm_consumed, pcm_dropped, pcm_empty_events;
static bool pcm_started, pcm_starved;

void blit_audio_get_diagnostics(blit_pcm_diagnostics_t *out) {
    if (!out) return;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    *out = (blit_pcm_diagnostics_t){PCM_RING_SIZE - 1,
        (pcm_head - pcm_tail + PCM_RING_SIZE) % PCM_RING_SIZE,
        pcm_peak, pcm_pushed, pcm_consumed, pcm_dropped, pcm_empty_events};
    if (!primask) __enable_irq();
}

void blit_audio_reset(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint32_t volume = blit_audio_volume;
    blit_audio_init();
    blit_audio_volume = volume;
    pcm_head = pcm_tail = 0;
    pcm_peak = pcm_pushed = pcm_consumed = pcm_dropped = pcm_empty_events = 0;
    pcm_started = pcm_starved = false;
    if (!primask) __enable_irq();
}
void blit_audio_pcm_push(const int16_t *samples, int count) {
    if (!samples || count <= 0) return;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    int accepted = 0;
    for (int i = 0; i < count; i++) {
        uint32_t next = (pcm_head + 1) % PCM_RING_SIZE;
        if (next == pcm_tail) break;   /* full: discard the unqueued batch tail */
        pcm_ring[pcm_head] = samples[i];
        pcm_head = next;
        ++accepted;
    }
    pcm_pushed += (uint32_t)accepted;
    pcm_dropped += (uint32_t)(count - accepted);
    if (accepted) { pcm_started = true; pcm_starved = false; }
    uint32_t fill = (pcm_head - pcm_tail + PCM_RING_SIZE) % PCM_RING_SIZE;
    if (fill > pcm_peak) pcm_peak = fill;
    if (!primask) __enable_irq();
}

int blit_audio_pcm_fill(void) {
    uint32_t head = pcm_head, tail = pcm_tail;
    return (int)((head - tail + PCM_RING_SIZE) % PCM_RING_SIZE);
}
#endif /* BLIT_APP_BUILD */

/* --- Internal Noise PRNG (Xorshift) --- */

static uint32_t prng_xorshift_next() {
    uint32_t x = prng_xorshift_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    prng_xorshift_state = x;
    return x;
}

/** @brief Returns a pseudo-random value for noise generation. */
static int32_t prng_normal() {
    uint32_t r0 = prng_xorshift_next();
    uint32_t r1 = prng_xorshift_next();
    uint32_t n = ((r0 & 0xffff) + (r1 & 0xffff) + (r0 >> 16) + (r1 >> 16)) / 2;
    return (int32_t)n - 0xffff;
}

/** @brief Pre-calculated sine wave table (256 samples) */
static const int16_t sine_waveform[256] = {
    -32768,-32758,-32729,-32679,-32610,-32522,-32413,-32286,-32138,-31972,-31786,-31581,-31357,-31114,-30853,-30572,-30274,-29957,-29622,-29269,-28899,-28511,-28106,-27684,-27246,-26791,-26320,-25833,-25330,-24812,-24279,-23732,-23170,-22595,-22006,-21403,-20788,-20160,-19520,-18868,-18205,-17531,-16846,-16151,-15447,-14733,-14010,-13279,-12540,-11793,-11039,-10279,-9512,-8740,-7962,-7180,-6393,-5602,-4808,-4011,-3212,-2411,-1608,-804,0,804,1608,2411,3212,4011,4808,5602,6393,7180,7962,8740,9512,10279,11039,11793,12540,13279,14010,14733,15447,16151,16846,17531,18205,18868,19520,20160,20788,21403,22006,22595,23170,23732,24279,24812,25330,25833,26320,26791,27246,27684,28106,28511,28899,29269,29622,29957,30274,30572,30853,31114,31357,31581,31786,31972,32138,32286,32413,32522,32610,32679,32729,32758,32767,32758,32729,32679,32610,32522,32413,32286,32138,31972,31786,31581,31357,31114,30853,30572,30274,29957,29622,29269,28899,28511,28106,27684,27246,26791,26320,25833,25330,24812,24279,23732,23170,22595,22006,21403,20788,20160,19520,18868,18205,17531,16846,16151,15447,14733,14010,13279,12540,11793,11039,10279,9512,8740,7962,7180,6393,5602,4808,4011,3212,2411,1608,804,0,-804,-1608,-2411,-3212,-4011,-4808,-5602,-6393,-7180,-7962,-8740,-9512,-10279,-11039,-11793,-12540,-13279,-14010,-14733,-15447,-16151,-16846,-17531,-18205,-18868,-19520,-20160,-20788,-21403,-22006,-22595,-23170,-23732,-24279,-24812,-25330,-25833,-26320,-26791,-27246,-27684,-28106,-28511,-28899,-29269,-29622,-29957,-30274,-30572,-30853,-31114,-31357,-31581,-31786,-31972,-32138,-32286,-32413,-32522,-32610,-32679,-32729,-32758
};

/* --- ADSR Envelope Control --- */

void blit_audio_channel_trigger_attack(blit_audio_channel_t *c) {
    c->adsr_frame = 0;
    c->adsr_phase = BLIT_ADSR_ATTACK;
    c->adsr_end_frame = (c->attack_ms * BLIT_SAMPLE_RATE) / 1000;
    if (c->adsr_end_frame == 0) c->adsr_end_frame = 1;
    c->adsr_step = ((int32_t)0xffffff - (int32_t)c->adsr) / (int32_t)c->adsr_end_frame;
}

void blit_audio_channel_trigger_decay(blit_audio_channel_t *c) {
    c->adsr_frame = 0;
    c->adsr_phase = BLIT_ADSR_DECAY;
    c->adsr_end_frame = (c->decay_ms * BLIT_SAMPLE_RATE) / 1000;
    if (c->adsr_end_frame == 0) c->adsr_end_frame = 1;
    c->adsr_step = ((int32_t)(c->sustain << 8) - (int32_t)c->adsr) / (int32_t)c->adsr_end_frame;
}

void blit_audio_channel_trigger_sustain(blit_audio_channel_t *c) {
    if(c->sustain == 0) {
        blit_audio_channel_off(c);
        return;
    }
    c->adsr_frame = 0;
    c->adsr_phase = BLIT_ADSR_SUSTAIN;
    c->adsr_end_frame = 0;
    c->adsr_step = 0;
    c->adsr = (uint32_t)(c->sustain << 8);
}

void blit_audio_channel_trigger_release(blit_audio_channel_t *c) {
    c->adsr_frame = 0;
    c->adsr_phase = BLIT_ADSR_RELEASE;
    c->adsr_end_frame = (c->release_ms * BLIT_SAMPLE_RATE) / 1000;
    if (c->adsr_end_frame == 0) c->adsr_end_frame = 1;
    c->adsr_step = (0 - (int32_t)c->adsr) / (int32_t)c->adsr_end_frame;
}

void blit_audio_channel_off(blit_audio_channel_t *c) {
    c->adsr_frame = 0;
    c->adsr_phase = BLIT_ADSR_OFF;
    c->adsr_step = 0;
}

// blit_audio_play_sample removed for firmware layout compatibility

/**
 * @brief  Returns true if any channel is actively producing sound.
 */
bool blit_is_audio_playing() {
    if(blit_audio_volume == 0) return false;
#ifndef BLIT_APP_BUILD
    /* b51: the game's PCM ring counts too — the amp must stay on while
     * the SDL shim is streaming game audio (the synth channels alone are
     * idle during gameplay; without this the amp shut down and the game
     * sounds were cut). */
    if (pcm_head != pcm_tail) return true;
#endif
    for(int c = 0; c < BLIT_CHANNEL_COUNT; c++) {
        if(blit_channels[c].volume > 0 && blit_channels[c].adsr_phase != BLIT_ADSR_OFF)
            return true;
    }
    return false;
}

/**
 * @brief  Mixer core: Generates the next single PCM frame by summing all active channels.
 * @return 16-bit unsigned PCM sample.
 */
uint16_t blit_get_audio_frame() {
    int32_t sample = 0;

    if(blit_audio_volume == 0) return 0x8000;

    /* P6: game PCM — primary source while present (the SDL shim feeds the
     * ring with SDLPoP's mixed 22050 Hz mono output). */
#ifndef BLIT_APP_BUILD
    if (pcm_head != pcm_tail) {
        sample += (int32_t)pcm_ring[pcm_tail];
        pcm_tail = (pcm_tail + 1) % PCM_RING_SIZE;
        ++pcm_consumed;
    } else if (pcm_started && !pcm_starved) {
        ++pcm_empty_events;
        pcm_starved = true;
    }
#endif

    for(int c = 0; c < BLIT_CHANNEL_COUNT; c++) {
        blit_audio_channel_t *channel = &blit_channels[c];

        // Update oscillator phase based on frequency
        // We use 32-bit fixed point for phase
        channel->waveform_offset += (uint32_t)(((uint64_t)channel->frequency << 32) / BLIT_SAMPLE_RATE);

        if(channel->adsr_phase == BLIT_ADSR_OFF) continue;

        // Transition ADSR phases
        if (channel->adsr_phase != BLIT_ADSR_SUSTAIN && channel->adsr_frame >= channel->adsr_end_frame) {
            switch (channel->adsr_phase) {
                case BLIT_ADSR_ATTACK:  blit_audio_channel_trigger_decay(channel); break;
                case BLIT_ADSR_DECAY:   blit_audio_channel_trigger_sustain(channel); break;
                case BLIT_ADSR_RELEASE: blit_audio_channel_off(channel); break;
                default: break;
            }
        }

        channel->adsr += channel->adsr_step;
        channel->adsr_frame++;

        // Periodic noise state update
        if (channel->waveforms & BLIT_WAVEFORM_NOISE) {
            // Update noise roughly every cycle of the frequency
             if ((channel->waveform_offset >> 16) != (uint32_t)((channel->waveform_offset - (uint32_t)(((uint64_t)channel->frequency << 32) / BLIT_SAMPLE_RATE)) >> 16)) {
                channel->noise = (int16_t)prng_normal();
            }
        }

        // Generate and sum active waveforms for this channel
        if(channel->waveforms) {
            uint8_t waveform_count = 0;
            int32_t channel_sample = 0;

            if(channel->waveforms & BLIT_WAVEFORM_NOISE) {
                channel_sample += channel->noise;
                waveform_count++;
            }
            if(channel->waveforms & BLIT_WAVEFORM_SAW) {
                channel_sample += (int32_t)(channel->waveform_offset >> 16) - 0x7fff;
                waveform_count++;
            }
            if (channel->waveforms & BLIT_WAVEFORM_TRIANGLE) {
                uint16_t tri = (channel->waveform_offset >> 16);
                if (tri < 0x8000) {
                    channel_sample += (int32_t)(tri * 2) - 0x7fff;
                } else {
                    channel_sample += 0x7fff - (int32_t)((tri - 0x8000) * 2);
                }
                waveform_count++;
            }
            if (channel->waveforms & BLIT_WAVEFORM_SQUARE) {
                channel_sample += (channel->waveform_offset < channel->pulse_width << 16) ? 0x7fff : -0x7fff;
                waveform_count++;
            }
            if(channel->waveforms & BLIT_WAVEFORM_SINE) {
                channel_sample += sine_waveform[channel->waveform_offset >> 24];
                waveform_count++;
            }
            if(channel->waveforms & BLIT_WAVEFORM_WAVE) {
                channel_sample += channel->wave_buffer[channel->wave_buf_pos];
                if (++channel->wave_buf_pos == 64) {
                    channel->wave_buf_pos = 0;
                    if(channel->wave_buffer_callback)
                        channel->wave_buffer_callback(channel);
                }
                waveform_count++;
            }
            // BLIT_WAVEFORM_SAMPLE removed for firmware layout compatibility

            if (waveform_count > 0) {
                // Normalize, Apply ADSR, then Channel Volume
                channel_sample /= waveform_count;
                // adsr is 24-bit, volume is 16-bit. 
                int64_t gain = ((int64_t)channel->adsr * channel->volume) >> 24;
                channel_sample = (int32_t)((channel_sample * gain) >> 16);

                // Optional Low-pass filtering
                if (channel->filter_enable) {
                    float filter_epow = 1.0f - expf(-(1.0f / (float)BLIT_SAMPLE_RATE) * 2.0f * BLIT_PI * (float)channel->filter_cutoff_frequency);
                    channel_sample += (int32_t)((float)(channel_sample - channel->filter_last_sample) * filter_epow);
                }
                channel->filter_last_sample = channel_sample;
                sample += channel_sample;
            }
        }
    }

    // Apply Master Volume and convert to 16-bit unsigned
    sample = (int32_t)((int64_t)sample * blit_audio_volume >> 16);
    
    // Clamp to 16-bit signed range before shifting to unsigned
    if (sample > 32767) sample = 32767;
    if (sample < -32768) sample = -32768;

    return (uint16_t)(sample + 0x8000);
}

/**
 * @brief  Updates a buffer of samples (for DMA-based audio drivers).
 */
void blit_audio_render_buffer(uint16_t *buffer, uint32_t samples) {
    for (uint32_t i = 0; i < samples; i++) {
        buffer[i] = blit_get_audio_frame();
    }
}

void blit_audio_set_volume(float volume) {
    if (volume < 0) volume = 0;
    if (volume > 2.0f) volume = 2.0f; // Allow 2x boost
    blit_audio_volume = (uint32_t)(volume * 65535.0f);
}
