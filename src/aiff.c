#include "shuffle/aiff.h"

static uint16_t be16(const uint8_t *p){return (uint16_t)((uint16_t)p[0]<<8|p[1]);}
static uint32_t be32(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static int tag(const uint8_t *p,const char *s){return p[0]==(uint8_t)s[0]&&p[1]==(uint8_t)s[1]&&p[2]==(uint8_t)s[2]&&p[3]==(uint8_t)s[3];}
/* AIFF uses an 80-bit extended float. Accept only positive integral Hz. */
static uint32_t rate80(const uint8_t *p){
    uint16_t exp=be16(p);
    if(exp<16383||exp>16401||!(p[2]&128))return 0;
    uint64_t mant=(uint64_t)be32(p+2)<<32|be32(p+6);
    unsigned shift=63u-(exp-16383u);
    if(mant&((UINT64_C(1)<<shift)-1))return 0;
    uint64_t rate=mant>>shift;
    return rate<=384000?(uint32_t)rate:0;
}
enum wav_status aiff_open(struct aiff_stream *out,wav_read_fn read,void *ctx,uint32_t size){
    uint8_t h[18];
    if(!out||!read||size<12)return WAV_INVALID;
    if(read(ctx,0,h,12))return WAV_IO;
    if(!tag(h,"FORM"))return WAV_INVALID;
    if(tag(h+8,"AIFC"))return WAV_UNSUPPORTED;
    if(!tag(h+8,"AIFF"))return WAV_INVALID;
    uint32_t form=be32(h+4);
    if(form<4||form>size-8)return WAV_INVALID;
    uint32_t end=form+8,pos=12,frames=0;
    int comm=0,ssnd=0;
    struct aiff_stream t={read,ctx,0,0,0,0,0,0};
    for(unsigned chunks=0;pos<end;++chunks){
        if(chunks>=1024||end-pos<8)return WAV_INVALID;
        if(read(ctx,pos,h,8))return WAV_IO;
        uint32_t n=be32(h+4),start=pos+8;
        if(n>end-start||(n&1u)>end-start-n)return WAV_INVALID;
        if(tag(h,"COMM")){
            if(comm||n!=18)return WAV_INVALID;
            if(read(ctx,start,h,18))return WAV_IO;
            t.channels=be16(h);frames=be32(h+2);t.bits=be16(h+6);t.sample_rate=rate80(h+8);
            if((t.channels!=1&&t.channels!=2)||(t.bits!=16&&t.bits!=24))return WAV_UNSUPPORTED;
            if(!t.sample_rate)return WAV_UNSUPPORTED;
            comm=1;
        }else if(tag(h,"SSND")){
            if(ssnd||n<8)return WAV_INVALID;
            if(read(ctx,start,h,8))return WAV_IO;
            uint32_t skip=be32(h),block=be32(h+4);
            if(skip>n-8)return WAV_INVALID;
            if(block)return WAV_UNSUPPORTED;
            t.data_offset=start+8+skip;t.data_size=n-8-skip;ssnd=1;
        }
        pos=start+n+(n&1u);
    }
    if(!comm||!ssnd||(uint64_t)frames*t.channels*(t.bits/8u)!=t.data_size)return WAV_INVALID;
    *out=t;return WAV_OK;
}
int aiff_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *channels,uint32_t *rate){
    struct aiff_stream *s=ctx;
    if(!got||!channels||!rate)return -1;
    *got=0;*channels=0;*rate=0;
    if(!s||!s->read||!out||(s->channels!=1&&s->channels!=2)||
       (s->bits!=16&&s->bits!=24)||cap<s->channels||s->cursor>s->data_size||
       s->data_offset>UINT32_MAX-s->data_size)return -1;
    unsigned bytes=s->bits/8u,framebytes=bytes*s->channels;
    if(s->cursor%framebytes||s->data_size%framebytes)return -1;
    *channels=s->channels;*rate=s->sample_rate;
    size_t frames=cap/s->channels,remain=(s->data_size-s->cursor)/framebytes;
    if(frames>remain)frames=remain;
    uint8_t raw[256];
    while(*got<frames){
        size_t n=frames-*got,max=sizeof raw/framebytes;
        if(n>max)n=max;
        if(s->read(s->ctx,s->data_offset+s->cursor,raw,n*framebytes))return -1;
        for(size_t i=0;i<n*s->channels;++i){
            uint16_t u=be16(raw+i*bytes);
            out[*got*s->channels+i]=(int16_t)(u<32768u?(int32_t)u:(int32_t)u-65536);
        }
        s->cursor+=(uint32_t)(n*framebytes);*got+=n;
    }
    return 0;
}
