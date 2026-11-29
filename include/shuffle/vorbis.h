#ifndef SHUFFLE_VORBIS_H
#define SHUFFLE_VORBIS_H
#include "shuffle/wav.h"
#include "ivorbisfile.h"
struct vorbis_stream {
    OggVorbis_File decoder;
    wav_read_fn read;
    void *ctx;
    uint32_t size,pos,rate;
    uint16_t channels;
    int opened,io_error;
};
int shuffle_vorbis_open(struct vorbis_stream *,wav_read_fn,void *,uint32_t);
void shuffle_vorbis_close(struct vorbis_stream *);
int shuffle_vorbis_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
