#ifndef SHUFFLE_WAV_H
#define SHUFFLE_WAV_H
#include <stddef.h>
#include <stdint.h>
/* Reads exactly n bytes at offset; return 0 on success. */
typedef int (*wav_read_fn)(void *ctx, uint32_t offset, uint8_t *dst, size_t n);
enum wav_status { WAV_OK, WAV_INVALID, WAV_UNSUPPORTED, WAV_IO };
struct wav_stream {
    wav_read_fn read;
    void *ctx;
    uint32_t sample_rate, data_offset, data_size, cursor;
    uint16_t channels;
};
enum wav_status wav_open(struct wav_stream *out, wav_read_fn read, void *ctx, uint32_t file_size);
/* Interleaved signed 16-bit PCM; mono remains mono. frames_read may be zero at EOF. */
enum wav_status wav_read_frames(struct wav_stream *s, int16_t *out, size_t sample_capacity,
                               size_t *frames_read);
#endif
