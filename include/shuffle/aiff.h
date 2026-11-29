#ifndef SHUFFLE_AIFF_H
#define SHUFFLE_AIFF_H
#include "shuffle/wav.h"
struct aiff_stream {
    wav_read_fn read;
    void *ctx;
    uint32_t sample_rate,data_offset,data_size,cursor;
    uint16_t channels,bits;
};
enum wav_status aiff_open(struct aiff_stream *,wav_read_fn,void *,uint32_t);
int aiff_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
