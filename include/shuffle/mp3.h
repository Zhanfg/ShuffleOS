#ifndef SHUFFLE_MP3_H
#define SHUFFLE_MP3_H
#include "shuffle/wav.h"
#include "minimp3.h"
/* Caller owns the workspace. No dynamic allocation; actual RAM budget TBD. */
struct mp3_stream {
    mp3dec_t decoder;
    wav_read_fn read;
    void *ctx;
    uint32_t size,offset,window_at;
    size_t window_size,frames,cursor;
    uint16_t channels;
    uint32_t rate;
    int16_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
    uint8_t compressed[8192];
};
int mp3_open(struct mp3_stream *,wav_read_fn,void *,uint32_t);
int mp3_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
