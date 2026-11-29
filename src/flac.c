#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_SIMD
#define DR_FLAC_IMPLEMENTATION
#include "shuffle/flac.h"
#include <stdint.h>

static void *allocate(size_t n,void *ctx) {
    struct flac_stream *s=ctx;
    size_t a=_Alignof(max_align_t);
    size_t pad=(a-s->used%a)%a;
    if (pad>s->capacity-s->used || n>s->capacity-s->used-pad) return 0;
    s->used+=pad;
    void *p=s->arena+s->used;
    s->used+=n; return p;
}
static void release(void *p,void *ctx) {(void)p;(void)ctx;}
static size_t read_cb(void *ctx,void *out,size_t n) {
    struct flac_stream *s=ctx;
    if (n>s->size-s->pos) n=s->size-s->pos;
    if (!n) return 0;
    if (s->read(s->ctx,s->pos,out,n)) {s->io_error=1;return 0;}
    s->pos+=(uint32_t)n;return n;
}
static drflac_bool32 seek_cb(void *ctx,int off,drflac_seek_origin origin) {
    struct flac_stream *s=ctx;
    int64_t base=origin==DRFLAC_SEEK_SET?0:origin==DRFLAC_SEEK_CUR?s->pos:s->size;
    int64_t pos=base+off;
    if (pos<0 || pos>s->size) return DRFLAC_FALSE;
    s->pos=(uint32_t)pos;return DRFLAC_TRUE;
}
static drflac_bool32 tell_cb(void *ctx,drflac_int64 *pos) {
    *pos=((struct flac_stream*)ctx)->pos;return DRFLAC_TRUE;
}
int flac_open(struct flac_stream *s,wav_read_fn read,void *ctx,uint32_t size,void *arena,size_t cap) {
    if (!s) return -1;
    s->decoder=0;
    if (!read || !arena || (uintptr_t)arena%_Alignof(max_align_t) || size<42 || !cap) return -1;
    uint8_t magic[4];
    if (read(ctx,0,magic,4) || magic[0]!='f'||magic[1]!='L'||magic[2]!='a'||magic[3]!='C') return -1;
    s->read=read;s->ctx=ctx;s->size=size;s->pos=0;s->arena=arena;s->capacity=cap;s->used=0;s->decoded=0;s->io_error=0;
    drflac_allocation_callbacks callbacks={s,allocate,0,release};
    s->decoder=drflac_open(read_cb,seek_cb,tell_cb,s,&callbacks);
    if (!s->decoder) return -1;
    if (s->io_error || s->decoder->channels<1 || s->decoder->channels>2 || !s->decoder->sampleRate ||
        s->decoder->bitsPerSample<8 || s->decoder->bitsPerSample>24) {flac_close(s);return -1;}
    return 0;
}
void flac_close(struct flac_stream *s) {
    if (s && s->decoder) {drflac_close(s->decoder);s->decoder=0;}
}
int flac_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *channels,uint32_t *rate) {
    struct flac_stream *s=ctx;
    if (!got || !channels || !rate) return -1;
    *got=0;*channels=0;*rate=0;
    if (!s || !s->decoder || !out || cap<s->decoder->channels || s->io_error) return -1;
    *channels=(uint16_t)s->decoder->channels;*rate=s->decoder->sampleRate;
    *got=(size_t)drflac_read_pcm_frames_s16(s->decoder,cap/ *channels,out);
    s->decoded+=*got;
    if (s->io_error || (!*got && s->decoder->totalPCMFrameCount && s->decoded!=s->decoder->totalPCMFrameCount)) return -1;
    return 0;
}
