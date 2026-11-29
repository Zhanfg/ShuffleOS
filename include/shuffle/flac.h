#ifndef SHUFFLE_FLAC_H
#define SHUFFLE_FLAC_H
#include "shuffle/wav.h"
#include "dr_flac.h"
struct flac_stream {
    drflac *decoder;
    wav_read_fn read;
    void *ctx;
    uint32_t size,pos;
    unsigned char *arena;
    size_t capacity,used;
    uint64_t decoded;
    int io_error;
};
/* Arena must be aligned to max_align_t and remain alive until close. */
int flac_open(struct flac_stream *,wav_read_fn,void *,uint32_t,void *,size_t);
void flac_close(struct flac_stream *);
int flac_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
