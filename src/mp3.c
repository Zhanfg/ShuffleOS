#include "shuffle/mp3.h"
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

int mp3_open(struct mp3_stream *s,wav_read_fn read,void *ctx,uint32_t size)
{
    uint8_t h[10];
    if (!s || !read || size<4) return -1;
    s->read=0;
    uint32_t offset=0;
    if (size>=10) {
        if (read(ctx,0,h,10)) return -1;
        if (h[0]=='I' && h[1]=='D' && h[2]=='3') {
            if (h[3]<2 || h[3]>4 || ((h[6]|h[7]|h[8]|h[9])&128)) return -1;
            uint32_t tag=((uint32_t)h[6]<<21)|((uint32_t)h[7]<<14)|((uint32_t)h[8]<<7)|h[9];
            offset=10+tag+((h[3]==4 && (h[5]&16))?10u:0u);
            if (offset>=size) return -1;
        }
    }
    /* Strip a trailing ID3v1 tag, if present. */
    if (size-offset>=128) {
        if (read(ctx,size-128,h,3)) return -1;
        if (h[0]=='T' && h[1]=='A' && h[2]=='G') size-=128;
    }
    if (size-offset<4) return -1;
    mp3dec_init(&s->decoder);
    s->ctx=ctx; s->size=size; s->offset=offset;
    s->window_at=0; s->window_size=0; s->frames=0; s->cursor=0;
    s->channels=0; s->rate=0; s->read=read;
    return 0;
}

static int next_frame(struct mp3_stream *s)
{
    for (unsigned tries=0; tries<64; ++tries) {
        if (s->offset==s->size) return s->rate?0:-1;
        if (s->offset>s->size) return -1;
        size_t remaining=s->size-s->offset;
        size_t want=remaining<sizeof s->compressed?remaining:sizeof s->compressed;
        /* Reuse an existing window when it still has adequate lookahead. */
        size_t at=0;
        if (s->window_size && s->offset>=s->window_at) at=s->offset-s->window_at;
        if (!s->window_size || s->offset<s->window_at || at>=s->window_size ||
            (s->window_size-at<4096 && s->window_size-at<remaining)) {
            if (s->read(s->ctx,s->offset,s->compressed,want)) return -1;
            s->window_at=s->offset; s->window_size=want; at=0;
        }
        mp3dec_frame_info_t info={0};
        int got=mp3dec_decode_frame(&s->decoder,s->compressed+at,(int)(s->window_size-at),s->pcm,&info);
        if (info.frame_bytes<=0 || (size_t)info.frame_bytes>s->window_size-at) return -1;
        s->offset+=(uint32_t)info.frame_bytes;
        if (got<0 || got>1152) return -1;
        if (!got) continue;
        if (info.layer!=3 || (info.channels!=1 && info.channels!=2) || info.hz<=0) return -1;
        if (s->rate && (s->rate!=(uint32_t)info.hz || s->channels!=(uint16_t)info.channels)) return -1;
        s->rate=(uint32_t)info.hz; s->channels=(uint16_t)info.channels;
        s->frames=(size_t)got; s->cursor=0;
        return 1;
    }
    return -1;
}
int mp3_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *channels,uint32_t *rate)
{
    struct mp3_stream *s=ctx;
    if (!got || !channels || !rate) return -1;
    *got=0; *channels=0; *rate=0;
    if (!s || !s->read || !out || cap<2) return -1;
    if (s->cursor==s->frames) {
        int status=next_frame(s);
        if (status<=0) return status;
    }
    size_t frames=s->frames-s->cursor;
    if (frames>cap/s->channels) frames=cap/s->channels;
    for (size_t i=0;i<frames*s->channels;++i) out[i]=s->pcm[s->cursor*s->channels+i];
    s->cursor+=frames;
    *got=frames; *channels=s->channels; *rate=s->rate;
    return 0;
}
