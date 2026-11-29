#include "shuffle/wav.h"

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static int tag(const uint8_t *p, const char *t) {
    return p[0]==(uint8_t)t[0] && p[1]==(uint8_t)t[1] && p[2]==(uint8_t)t[2] && p[3]==(uint8_t)t[3];
}
enum wav_status wav_open(struct wav_stream *out, wav_read_fn read, void *ctx, uint32_t size) {
    uint8_t h[16];
    if (!out || !read || size < 12) return WAV_INVALID;
    if (read(ctx,0,h,12)) return WAV_IO;
    if (!tag(h,"RIFF") || !tag(h+8,"WAVE")) return WAV_INVALID;
    uint32_t riff=le32(h+4);
    if (riff<4 || riff>size-8) return WAV_INVALID;
    uint32_t end=riff+8, pos=12;
    struct wav_stream tmp = {read,ctx,0,0,0,0,0};
    int fmt=0, data=0;
    for (unsigned chunks=0; pos<end; ++chunks) {
        if (chunks>=1024 || end-pos<8) return WAV_INVALID;
        if (read(ctx,pos,h,8)) return WAV_IO;
        uint32_t n=le32(h+4), start=pos+8;
        if (n>end-start || (n&1u)>end-start-n) return WAV_INVALID;
        if (tag(h,"fmt ")) {
            if (fmt || n<16) return WAV_INVALID;
            if (read(ctx,start,h,16)) return WAV_IO;
            uint16_t enc=le16(h), channels=le16(h+2), align=le16(h+12), bits=le16(h+14);
            uint32_t rate=le32(h+4), bytes=le32(h+8);
            if (enc!=1 || bits!=16 || (channels!=1 && channels!=2)) return WAV_UNSUPPORTED;
            if (!rate || rate>384000u || align!=channels*2u || bytes!=rate*align) return WAV_INVALID;
            tmp.channels=channels; tmp.sample_rate=rate; fmt=1;
        } else if (tag(h,"data")) {
            if (data) return WAV_INVALID;
            tmp.data_offset=start; tmp.data_size=n; data=1;
        }
        pos=start+n+(n&1u);
    }
    if (!fmt || !data || tmp.data_size%(tmp.channels*2u)) return WAV_INVALID;
    *out=tmp;
    return WAV_OK;
}
enum wav_status wav_read_frames(struct wav_stream *s, int16_t *out, size_t capacity, size_t *done) {
    if (!done) return WAV_INVALID;
    *done=0;
    if (!s || !s->read || (!out && capacity) || (s->channels!=1 && s->channels!=2)
        || s->cursor>s->data_size || s->data_offset>UINT32_MAX-s->data_size
        || s->cursor%(s->channels*2u)) return WAV_INVALID;
    uint8_t raw[256];
    size_t frames=capacity/s->channels;
    uint32_t remain=(s->data_size-s->cursor)/(s->channels*2u);
    if (frames>remain) frames=remain;
    while (*done<frames) {
        size_t take=frames-*done, max=sizeof raw/(s->channels*2u);
        if (take>max) take=max;
        size_t samples=take*s->channels, bytes=samples*2u;
        if (s->read(s->ctx,s->data_offset+s->cursor,raw,bytes)) return WAV_IO;
        for (size_t i=0;i<samples;++i) {
            uint16_t u=le16(raw+2*i);
            out[*done*s->channels+i]=(int16_t)(u<32768u?(int32_t)u:(int32_t)u-65536);
        }
        s->cursor+=(uint32_t)bytes;
        *done+=take;
    }
    return WAV_OK;
}
