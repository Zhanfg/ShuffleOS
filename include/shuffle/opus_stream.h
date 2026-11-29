#ifndef SHUFFLE_OPUS_STREAM_H
#define SHUFFLE_OPUS_STREAM_H
#include "shuffle/wav.h"
#include <opus.h>
/* Single logical Ogg Opus stream, mapping family 0. Caller-owned memory. */
struct opus_stream {
    wav_read_fn read;
    void *ctx;
    OpusDecoder *decoder;
    uint32_t size,pos,serial,seq,page_end,body_at;
    uint64_t granule,decoded;
    unsigned segments,segment,flags,have_page,finished,channels,skip;
    size_t cursor,frames;
    uint8_t lace[255],packet[8192];
    int16_t pcm[5760*2];
};
int shuffle_opus_open(struct opus_stream *,wav_read_fn,void *,uint32_t,void *,size_t);
int shuffle_opus_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
