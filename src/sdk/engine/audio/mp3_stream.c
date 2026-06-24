/**
 * @file    mp3_stream.c
 * @brief   MP3 audio file streaming directly from SD card.
 */

#include "mp3_stream.h"
#include <stdlib.h>
#include <string.h>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3.h"

#define MP3_FILE_BUFFER_SIZE (1024 * 4)

static void blit_mp3_stream_read(blit_mp3_stream_t *stream, int32_t len);
static void blit_mp3_stream_decode(blit_mp3_stream_t *stream, int buf_index);
static int  blit_mp3_stream_calc_duration(blit_mp3_stream_t *stream);
static void blit_mp3_stream_static_callback(blit_audio_channel_t *channel);
static void blit_mp3_stream_callback(blit_mp3_stream_t *stream, blit_audio_channel_t *channel);

/**
 * @brief Initializes an MP3 stream structure and allocates the minimp3 decoder state.
 * @param stream Pointer to the stream object.
 */
void blit_mp3_stream_init(blit_mp3_stream_t *stream) {
    memset(stream, 0, sizeof(blit_mp3_stream_t));
    stream->channel = -1;
    stream->mp3dec = malloc(sizeof(mp3dec_t)); // Allocate minimp3 state
}

/**
 * @brief Cleans up an MP3 stream, freeing the decoder and file buffers.
 * @param stream Pointer to the stream object.
 */
void blit_mp3_stream_deinit(blit_mp3_stream_t *stream) {
    blit_mp3_stream_pause(stream);
    
    if (stream->mp3dec) {
        free(stream->mp3dec);
        stream->mp3dec = NULL;
    }

    if (stream->file.fh) {
        blit_file_close(&stream->file);
        stream->file.fh = NULL;
    }

    if (stream->file_buffer) {
        free(stream->file_buffer);
        stream->file_buffer = NULL;
    }
}

bool blit_mp3_stream_load(blit_mp3_stream_t *stream, const char *filename, bool do_duration_calc) {
    if (stream->channel != -1) {
        blit_audio_channel_off(&blit_channels[stream->channel]);
    }

    stream->current_sample = NULL;
    stream->buffered_samples = 0;
    stream->need_convert = false;

    if (stream->file.fh) {
        blit_file_close(&stream->file);
        stream->file.fh = NULL;
    }

    stream->file = blit_file_open(filename, BLIT_FILE_READ);
    if (!stream->file.fh) {
        return false;
    }

    stream->file_buffer_filled = 0;
    stream->file_offset = 0;
    blit_mp3_stream_read(stream, 0);

    if (stream->file_buffer_filled <= 0) {
        return false;
    }

    if (do_duration_calc) {
        mp3dec_init((mp3dec_t *)stream->mp3dec);
        stream->duration_ms = blit_mp3_stream_calc_duration(stream);
    } else {
        stream->duration_ms = 0;
    }

    // Start the decoder
    mp3dec_init((mp3dec_t *)stream->mp3dec);

    return true;
}

void blit_mp3_stream_play(blit_mp3_stream_t *stream, int channel, int flags) {
    if (stream->file_buffer_filled <= 0) {
        return;
    }

    blit_mp3_stream_pause(stream);

    stream->channel = channel;
    stream->play_flags = flags;

    if ((flags & BLIT_MP3_PLAY_FROM_START) && stream->buffered_samples) {
        blit_mp3_stream_restart(stream);
    }

    if (!stream->current_sample) {
        blit_mp3_stream_decode(stream, 0);
        blit_mp3_stream_decode(stream, 1);

        stream->cur_audio_buf = 0;
        stream->current_sample = stream->audio_buf[0];
        stream->end_sample = stream->current_sample + stream->data_size[0];
        blit_channels[channel].wave_buf_pos = 0;
    }

    blit_channels[channel].waveforms = BLIT_WAVEFORM_WAVE;
    blit_channels[channel].user_data = stream;
    blit_channels[channel].wave_buffer_callback = blit_mp3_stream_static_callback;
    blit_channels[channel].volume = 0xFFFF;
    blit_channels[channel].sustain = 0xFFFF; // Must be non-zero for trigger_sustain to work!

    blit_audio_channel_trigger_sustain(&blit_channels[channel]);
}

void blit_mp3_stream_pause(blit_mp3_stream_t *stream) {
    if (stream->channel != -1) {
        blit_audio_channel_off(&blit_channels[stream->channel]);
    }
}

void blit_mp3_stream_restart(blit_mp3_stream_t *stream) {
    bool was_playing = blit_mp3_stream_is_playing(stream);
    blit_mp3_stream_pause(stream);

    stream->file_buffer_filled = 0;
    stream->file_offset = 0;
    blit_mp3_stream_read(stream, 0);

    stream->current_sample = NULL;
    stream->buffered_samples = 0;

    mp3dec_init((mp3dec_t *)stream->mp3dec);

    if (was_playing) {
        blit_mp3_stream_play(stream, stream->channel, stream->play_flags);
    }
}

bool blit_mp3_stream_is_playing(const blit_mp3_stream_t *stream) {
    return stream->channel != -1 && blit_channels[stream->channel].adsr_phase == BLIT_ADSR_SUSTAIN;
}

void blit_mp3_stream_update(blit_mp3_stream_t *stream) {
    if (!stream->current_sample) return;

    for (int i = 0; i < 2; i++) {
        if (stream->data_size[i] == 0) {
            blit_mp3_stream_decode(stream, i);
        }
    }
}

/**
 * @brief Reads chunks of MP3 data from the SD card buffer and decodes them into PCM audio.
 *        This runs in the main thread (during the update loop) to keep the buffers full.
 * @param stream Pointer to the stream object.
 * @param buf_index Which of the two ping-pong buffers to fill.
 */
static void blit_mp3_stream_decode(blit_mp3_stream_t *stream, int buf_index) {
    int samples = 0;

    while (samples < 2304) {
        mp3dec_frame_info_t info = {0};
        int16_t pcm_frame[MINIMP3_MAX_SAMPLES_PER_FRAME];
        
        // Decode exactly one frame
        int frame_samples = mp3dec_decode_frame((mp3dec_t *)stream->mp3dec, stream->file_buffer, stream->file_buffer_filled, pcm_frame, &info);
        
        if (frame_samples <= 0) {
            // No more samples in current file buffer, try to read more from SD
            if (stream->file_buffer_filled < MP3_FILE_BUFFER_SIZE) {
                if (info.frame_bytes > 0) {
                    blit_mp3_stream_read(stream, info.frame_bytes);
                    continue;
                }
                break;
            }
            blit_mp3_stream_read(stream, 0); 
            if (stream->file_buffer_filled == 0) break; // Real EOF
            continue; 
        }

        // Advance the file buffer by the number of bytes consumed
        blit_mp3_stream_read(stream, info.frame_bytes);

        // Check if we need to downmix/resample
        if (info.hz != 22050 || info.channels != 1) {
            int freq_scale = info.hz / 22050;
            if (freq_scale == 0) freq_scale = 1;
            int div = info.channels * freq_scale;

            int out_samples = frame_samples / freq_scale;
            if (samples + out_samples > 2304) out_samples = 2304 - samples;

            for (int s = 0; s < out_samples; s++, samples++) {
                int32_t tmp = 0;
                for (int j = 0; j < div; j++) {
                    tmp += pcm_frame[s * div + j];
                }
                stream->audio_buf[buf_index][samples] = (int16_t)(tmp / div);
            }
        } else {
            // Optimal format
            int out_samples = frame_samples;
            if (samples + out_samples > 2304) out_samples = 2304 - samples;
            memcpy(&stream->audio_buf[buf_index][samples], pcm_frame, out_samples * sizeof(int16_t));
            samples += out_samples;
        }

        if (frame_samples < 1152) break; // End of file
    }

    if (!samples) {
        if (stream->play_flags & BLIT_MP3_PLAY_LOOP) {
            stream->file_offset = 0;
            stream->file_buffer_filled = 0;
            blit_mp3_stream_read(stream, 0);
            mp3dec_init((mp3dec_t *)stream->mp3dec);
            blit_mp3_stream_decode(stream, buf_index);
        } else {
            stream->data_size[buf_index] = -1;
        }
        return;
    }

    stream->data_size[buf_index] = samples;
}

/**
 * @brief Static trampoline callback required by the engine's audio channel system.
 * @param channel The hardware channel calling for more data.
 */
static void blit_mp3_stream_static_callback(blit_audio_channel_t *channel) {
    if (channel->user_data) {
        blit_mp3_stream_callback((blit_mp3_stream_t *)channel->user_data, channel);
    }
}

/**
 * @brief Core callback executed by the audio system when the 64-sample buffer needs refilling.
 *        This function runs in a high-priority interrupt context. It only pulls from the pre-decoded PCM buffers.
 * @param stream Pointer to the stream object.
 * @param channel The hardware channel calling for more data.
 */
static void blit_mp3_stream_callback(blit_mp3_stream_t *stream, blit_audio_channel_t *channel) {
    if (!stream->current_sample) {
        blit_audio_channel_off(channel);
        return;
    }

    int16_t *out = channel->wave_buffer;
    
    for (int i = 0; i < 64; i++) {
        // Check if we exhausted the current pre-decoded buffer
        if (stream->current_sample == stream->end_sample) {
            stream->data_size[stream->cur_audio_buf] = 0; // Mark this buffer as empty (needs decode)
            stream->cur_audio_buf = (stream->cur_audio_buf + 1) % 2; // Swap to alternate buffer

            if (stream->data_size[stream->cur_audio_buf] == -1) {
                // EOF reached
                stream->current_sample = stream->end_sample = NULL;
                for (; i < 64; i++) *(out++) = 0; // Fill rest with silence
                blit_audio_channel_off(channel);
                return;
            } else if (stream->data_size[stream->cur_audio_buf] > 0) {
                // Alternate buffer is ready, continue from start of it
                stream->current_sample = stream->audio_buf[stream->cur_audio_buf];
                stream->end_sample = stream->current_sample + stream->data_size[stream->cur_audio_buf];
            } else {
                // Buffer Underrun (Decoding didn't happen fast enough)
                for (; i < 64; i++) *(out++) = 0;
                return;
            }
        }

        // Copy sample
        *(out++) = *(stream->current_sample++);
    }

    stream->buffered_samples += 64;
}

static int blit_mp3_stream_calc_duration(blit_mp3_stream_t *stream) {
    unsigned int samples = 0;
    mp3dec_frame_info_t info = {0};

    while (stream->file_buffer_filled) {
        samples += mp3dec_decode_frame((mp3dec_t *)stream->mp3dec, stream->file_buffer, stream->file_buffer_filled, NULL, &info);
        blit_mp3_stream_read(stream, info.frame_bytes);
    }

    stream->file_offset = 0;
    stream->file_buffer_filled = 0;
    blit_mp3_stream_read(stream, 0);

    int len_ms = info.hz > 0 ? (int)(((uint64_t)samples * 1000) / info.hz) : 0;
    return len_ms;
}

static void blit_mp3_stream_read(blit_mp3_stream_t *stream, int32_t len) {
    if (!stream->file_buffer_filled) {
        if (!stream->file_buffer) {
            stream->file_buffer = malloc(MP3_FILE_BUFFER_SIZE);
        }
    }

    if (len < MP3_FILE_BUFFER_SIZE) {
        memmove(stream->file_buffer, stream->file_buffer + len, stream->file_buffer_filled - len);
    }

    stream->file_buffer_filled -= len;

    int32_t bytes_read = blit_file_read(&stream->file, stream->file_offset, 
                                        MP3_FILE_BUFFER_SIZE - stream->file_buffer_filled, 
                                        stream->file_buffer + stream->file_buffer_filled);

    if (bytes_read <= 0) return;

    stream->file_buffer_filled += bytes_read;
    stream->file_offset += bytes_read;
}
