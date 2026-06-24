/**
 * @file    mp3_stream.h
 * @brief   MP3 audio file streaming directly from SD card.
 */

#ifndef BLIT_MP3_STREAM_H
#define BLIT_MP3_STREAM_H

#include <stdint.h>
#include <stdbool.h>
#include "engine/file.h"
#include "engine/audio/audio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BLIT_MP3_PLAY_FROM_START = (1 << 0),
    BLIT_MP3_PLAY_LOOP       = (1 << 1)
} blit_mp3_play_flags_t;

typedef struct {
    blit_file_t file;
    uint32_t file_offset;
    
    uint8_t *file_buffer;
    int32_t file_buffer_filled;
    
    int channel;
    int play_flags;
    
    void *mp3dec; // Opaque pointer to mp3dec_t
    bool need_convert;
    
    int16_t audio_buf[2][2304] __attribute__((aligned(32)));
    int16_t *current_sample;
    int16_t *end_sample;
    int data_size[2];
    int cur_audio_buf;
    uint32_t buffered_samples;
    int duration_ms;
} blit_mp3_stream_t;

/**
 * @brief Initializes an MP3 stream object.
 */
void blit_mp3_stream_init(blit_mp3_stream_t *stream);

/**
 * @brief Cleans up an MP3 stream object.
 */
void blit_mp3_stream_deinit(blit_mp3_stream_t *stream);

/**
 * @brief Opens and parses an MP3 file from the SD card.
 */
bool blit_mp3_stream_load(blit_mp3_stream_t *stream, const char *filename, bool do_duration_calc);

/**
 * @brief Attaches the stream to a hardware audio channel and begins playback.
 */
void blit_mp3_stream_play(blit_mp3_stream_t *stream, int channel, int flags);

/**
 * @brief Pauses playback (turns off the channel).
 */
void blit_mp3_stream_pause(blit_mp3_stream_t *stream);

/**
 * @brief Restarts playback from the beginning of the audio data.
 */
void blit_mp3_stream_restart(blit_mp3_stream_t *stream);

/**
 * @brief Returns true if the stream is currently driving a channel.
 */
bool blit_mp3_stream_is_playing(const blit_mp3_stream_t *stream);

/**
 * @brief Refills the audio buffers. Must be called regularly in the main update loop!
 */
void blit_mp3_stream_update(blit_mp3_stream_t *stream);

/** @brief Get the total duration in ms */
static inline int blit_mp3_stream_get_duration(const blit_mp3_stream_t *s) { return s->duration_ms; }
/** @brief Get the number of buffered samples */
static inline uint32_t blit_mp3_stream_get_buffered(const blit_mp3_stream_t *s) { return s->buffered_samples; }

#ifdef __cplusplus
}
#endif

#endif // BLIT_MP3_STREAM_H
