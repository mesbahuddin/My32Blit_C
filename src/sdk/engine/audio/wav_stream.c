/**
 * @file    wav_stream.c
 * @brief   WAV audio file streaming directly from SD card.
 */

#include "wav_stream.h"
#include <stdlib.h>
#include <string.h>

#define WAV_FILE_BUFFER_SIZE 2048

// We don't need the packed struct anymore since we parse chunks dynamically

static void blit_wav_stream_read(blit_wav_stream_t *stream, int buffer_index);
static void blit_wav_stream_static_callback(blit_audio_channel_t *channel);
static void blit_wav_stream_callback(blit_wav_stream_t *stream, blit_audio_channel_t *channel);

/**
 * @brief Initializes a WAV stream structure, resetting all internal pointers and states.
 * @param stream Pointer to the stream object.
 */
void blit_wav_stream_init(blit_wav_stream_t *stream) {
    memset(stream, 0, sizeof(blit_wav_stream_t));
    stream->channel = -1;
    stream->file_buffers[0] = NULL;
    stream->file_buffers[1] = NULL;
}

/**
 * @brief Cleans up a WAV stream, closing the SD card file and freeing memory buffers.
 * @param stream Pointer to the stream object.
 */
void blit_wav_stream_deinit(blit_wav_stream_t *stream) {
    blit_wav_stream_pause(stream); // Safely unhook from the audio system first
    
    if (stream->file.fh) {
        blit_file_close(&stream->file);
        stream->file.fh = NULL;
    }

    // Free the two ping-pong buffers
    if (stream->file_buffers[0]) {
        free(stream->file_buffers[0]);
        stream->file_buffers[0] = NULL;
    }
    if (stream->file_buffers[1]) {
        free(stream->file_buffers[1]);
        stream->file_buffers[1] = NULL;
    }
}

/**
 * @brief Opens a WAV file from the SD card and parses its RIFF/WAVE header.
 * @param stream Pointer to the stream object.
 * @param filename Null-terminated path to the file (e.g., "music.wav").
 * @return true if successfully loaded and parsed, false otherwise.
 */
bool blit_wav_stream_load(blit_wav_stream_t *stream, const char *filename) {
    // If the stream is currently playing, force it to stop
    if (stream->channel != -1) {
        blit_audio_channel_off(&blit_channels[stream->channel]);
    }

    stream->current_sample = NULL;
    stream->buffered_samples = 0;

    if (stream->file.fh) {
        blit_file_close(&stream->file);
        stream->file.fh = NULL;
    }

    stream->file = blit_file_open(filename, BLIT_FILE_READ);
    if (!stream->file.fh) {
        return false;
    }

    char chunk_id[4];
    uint32_t chunk_size;
    
    // Read RIFF header (12 bytes: "RIFF", size, "WAVE")
    if (blit_file_read(&stream->file, 0, 4, chunk_id) != 4 || memcmp(chunk_id, "RIFF", 4) != 0) return false;
    if (blit_file_read(&stream->file, 4, 4, &chunk_size) != 4) return false;
    if (blit_file_read(&stream->file, 8, 4, chunk_id) != 4 || memcmp(chunk_id, "WAVE", 4) != 0) return false;

    uint32_t offset = 12;
    bool found_fmt = false;
    bool found_data = false;

    while (offset < stream->file.size) {
        if (blit_file_read(&stream->file, offset, 4, chunk_id) != 4) break;
        if (blit_file_read(&stream->file, offset + 4, 4, &chunk_size) != 4) break;

        if (memcmp(chunk_id, "fmt ", 4) == 0) {
            uint16_t fmt_format, fmt_channels, fmt_bits_per_sample;
            uint32_t fmt_sample_rate;

            blit_file_read(&stream->file, offset + 8, 2, &fmt_format);
            blit_file_read(&stream->file, offset + 10, 2, &fmt_channels);
            blit_file_read(&stream->file, offset + 12, 4, &fmt_sample_rate);
            blit_file_read(&stream->file, offset + 22, 2, &fmt_bits_per_sample);

            if (fmt_format != 1 || fmt_channels != 1 || 
                (fmt_sample_rate != 22050 && fmt_sample_rate != 11025)) {
                return false;
            }

            stream->bits_per_sample = fmt_bits_per_sample;
            stream->sample_rate = fmt_sample_rate;
            found_fmt = true;
        } else if (memcmp(chunk_id, "data", 4) == 0) {
            stream->file_data_len = chunk_size;
            stream->data_offset = offset + 8;
            found_data = true;
            break; // Stop parsing after finding data
        }

        offset += 8 + chunk_size;
        // Pad to word boundary
        if (chunk_size & 1) offset++;
    }

    if (!found_fmt || !found_data) {
        return false;
    }

    stream->duration_ms = (uint64_t)stream->file_data_len * 1000 / (stream->sample_rate * stream->bits_per_sample / 8);

    stream->file_buffer_filled[0] = 0;
    stream->file_buffer_filled[1] = 0;
    stream->file_offset = stream->data_offset;
    
    // Fill first buffer
    blit_wav_stream_read(stream, 0);
    // Fill second buffer
    blit_wav_stream_read(stream, 1);

    return true;
}

/**
 * @brief Attaches the stream to a hardware audio channel and begins playback.
 * @param stream Pointer to the stream object.
 * @param channel Hardware audio channel index (0-7).
 * @param flags Playback flags (e.g., BLIT_WAV_PLAY_LOOP).
 */
void blit_wav_stream_play(blit_wav_stream_t *stream, int channel, int flags) {
    if (stream->file_buffer_filled[0] <= 0) {
        return; // Nothing to play
    }

    blit_wav_stream_pause(stream);

    stream->channel = channel;
    stream->play_flags = flags;

    if ((flags & BLIT_WAV_PLAY_FROM_START) && stream->buffered_samples) {
        blit_wav_stream_restart(stream);
    }

    // Set up the initial playback pointers to point to the first buffer
    if (!stream->current_sample) {
        stream->cur_play_buf = 0;
        stream->current_sample = stream->file_buffers[0];
        stream->data_end = stream->file_buffers[0] + stream->file_buffer_filled[0];
        blit_channels[channel].wave_buf_pos = 0;
    }

    // Hook into the engine's audio channel system
    blit_channels[channel].waveforms = BLIT_WAVEFORM_WAVE;
    blit_channels[channel].user_data = stream;
    blit_channels[channel].wave_buffer_callback = blit_wav_stream_static_callback; // Set the DMA refill callback
    blit_channels[channel].volume = 0xFFFF;
    blit_channels[channel].sustain = 0xFFFF; // Must be non-zero for trigger_sustain to work!

    blit_audio_channel_trigger_sustain(&blit_channels[channel]);
}

void blit_wav_stream_pause(blit_wav_stream_t *stream) {
    if (stream->channel != -1) {
        blit_audio_channel_off(&blit_channels[stream->channel]);
    }
}

void blit_wav_stream_restart(blit_wav_stream_t *stream) {
    bool was_playing = blit_wav_stream_is_playing(stream);
    blit_wav_stream_pause(stream);

    stream->file_buffer_filled[0] = 0;
    stream->file_buffer_filled[1] = 0;
    stream->file_offset = stream->data_offset;
    
    // Retry reading from start
    blit_wav_stream_read(stream, 0);

    stream->current_sample = NULL;
    stream->buffered_samples = 0;

    if (was_playing) {
        blit_wav_stream_play(stream, stream->channel, stream->play_flags);
    }
}

bool blit_wav_stream_is_playing(const blit_wav_stream_t *stream) {
    return stream->channel != -1 && blit_channels[stream->channel].adsr_phase == BLIT_ADSR_SUSTAIN;
}

void blit_wav_stream_update(blit_wav_stream_t *stream) {
    if (!stream->current_sample) return;

    for (int i = 0; i < 2; i++) {
        if (stream->file_buffer_filled[i] == 0) {
            blit_wav_stream_read(stream, i);
        }
    }
}

static void blit_wav_stream_static_callback(blit_audio_channel_t *channel) {
    if (channel->user_data) {
        blit_wav_stream_callback((blit_wav_stream_t *)channel->user_data, channel);
    }
}

/**
 * @brief Core callback executed by the audio system when the 64-sample buffer needs refilling.
 *        This function runs in a high-priority interrupt context (usually during DMA half-transfer/transfer-complete).
 *        Therefore, it MUST be fast and NEVER touch the SD card directly.
 */
static void blit_wav_stream_callback(blit_wav_stream_t *stream, blit_audio_channel_t *channel) {
    if (!stream->current_sample) {
        blit_audio_channel_off(channel);
        return;
    }

    int16_t *out = channel->wave_buffer;
    
    for (int i = 0; i < 64; i++) {
        // Check if we need to swap to the next buffer
        if (stream->current_sample == stream->data_end) {
            stream->file_buffer_filled[stream->cur_play_buf] = 0; // Mark current as empty
            stream->cur_play_buf = (stream->cur_play_buf + 1) % 2; // Swap

            if (stream->file_buffer_filled[stream->cur_play_buf] == -1) {
                // EOF reached
                stream->current_sample = stream->data_end = NULL;
                for (; i < 64; i++) *(out++) = 0; // Fill rest with silence
                blit_audio_channel_off(channel);
                return;
            } else if (stream->file_buffer_filled[stream->cur_play_buf] > 0) {
                // New buffer is ready, continue from start of it
                stream->current_sample = stream->file_buffers[stream->cur_play_buf];
                stream->data_end = stream->current_sample + stream->file_buffer_filled[stream->cur_play_buf];
            } else {
                // Buffer Underrun - SD card too slow!
                for (; i < 64; i++) *(out++) = 0;
                return;
            }
        }

        // Output current sample
        if (stream->bits_per_sample == 8) {
            *(out++) = (*stream->current_sample << 8) - 0x8000;
        } else {
            *(out++) = *(const int16_t *)stream->current_sample;
        }

        // Advance sample pointer (handle 11025Hz doubling)
        if (stream->sample_rate == 22050 || (i & 1)) {
            stream->current_sample += stream->bits_per_sample / 8;
        }
    }
    stream->buffered_samples += 64;
}

static void blit_wav_stream_read(blit_wav_stream_t *stream, int buffer_index) {
    if (!stream->file_buffers[buffer_index]) {
        stream->file_buffers[buffer_index] = malloc(WAV_FILE_BUFFER_SIZE);
    }

    uint32_t max_len = WAV_FILE_BUFFER_SIZE;
    if (stream->file_data_len > 0 && (stream->file_data_len - stream->file_offset) < max_len) {
        max_len = stream->file_data_len - stream->file_offset;
    }

    int32_t bytes_read = blit_file_read(&stream->file, stream->file_offset, max_len, stream->file_buffers[buffer_index]);

    if (bytes_read <= 0) {
        if (stream->play_flags & BLIT_WAV_PLAY_LOOP) {
            // Loop back to start of data
            stream->file_offset = stream->data_offset;
            bytes_read = blit_file_read(&stream->file, stream->file_offset, WAV_FILE_BUFFER_SIZE, stream->file_buffers[buffer_index]);
        } else {
            stream->file_buffer_filled[buffer_index] = -1; // EOF
            return;
        }
    }

    stream->file_buffer_filled[buffer_index] = bytes_read;
    stream->file_offset += bytes_read;
}
