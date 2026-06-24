/**
 * @file    wav_stream.h
 * @brief   WAV audio file streaming directly from SD card.
 */

#ifndef BLIT_WAV_STREAM_H
#define BLIT_WAV_STREAM_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/file.h"
#include "engine/audio/audio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BLIT_WAV_PLAY_FROM_START = (1 << 0),
    BLIT_WAV_PLAY_LOOP       = (1 << 1)
} blit_wav_play_flags_t;

typedef struct {
    blit_file_t file;
    uint32_t file_offset;
    uint32_t file_data_len;
    uint32_t data_offset;
    
    uint8_t *file_buffers[2] __attribute__((aligned(32)));
    int32_t file_buffer_filled[2];
    
    int channel;
    int play_flags;
    
    const uint8_t *data_end;
    const uint8_t *current_sample;
    uint8_t bits_per_sample;
    uint16_t sample_rate;
    int cur_play_buf;
    
    unsigned int buffered_samples;
    int duration_ms;
} blit_wav_stream_t;

/**
 * @brief Initializes a WAV stream object (allocates buffers).
 */
void blit_wav_stream_init(blit_wav_stream_t *stream);

/**
 * @brief Cleans up a WAV stream object (frees buffers, closes file).
 */
void blit_wav_stream_deinit(blit_wav_stream_t *stream);

/**
 * @brief Opens and parses a WAV file from the SD card.
 */
bool blit_wav_stream_load(blit_wav_stream_t *stream, const char *filename);

/**
 * @brief Attaches the stream to a hardware audio channel and begins playback.
 */
void blit_wav_stream_play(blit_wav_stream_t *stream, int channel, int flags);

/**
 * @brief Pauses playback (turns off the channel).
 */
void blit_wav_stream_pause(blit_wav_stream_t *stream);

/**
 * @brief Restarts playback from the beginning of the audio data.
 */
void blit_wav_stream_restart(blit_wav_stream_t *stream);

/**
 * @brief Returns true if the stream is currently driving a channel.
 */
bool blit_wav_stream_is_playing(const blit_wav_stream_t *stream);

/**
 * @brief Refills the double buffers. Must be called regularly in the main update loop!
 */
void blit_wav_stream_update(blit_wav_stream_t *stream);

/** @brief Get the total duration in ms */
static inline int blit_wav_stream_get_duration(const blit_wav_stream_t *s) { return s->duration_ms; }
/** @brief Get the sample rate */
static inline uint16_t blit_wav_stream_get_sample_rate(const blit_wav_stream_t *s) { return s->sample_rate; }
/** @brief Get the number of buffered samples */
static inline unsigned int blit_wav_stream_get_buffered(const blit_wav_stream_t *s) { return s->buffered_samples; }

#ifdef __cplusplus
}
#endif

#endif // BLIT_WAV_STREAM_H
