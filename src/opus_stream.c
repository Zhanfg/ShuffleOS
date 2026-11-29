#include "shuffle/opus_stream.h"
static uint32_t le32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t le64(const uint8_t *p){return (uint64_t)le32(p)|((uint64_t)le32(p+4)<<32);}
static int match(const uint8_t *p,const char *s,unsigned n){for(unsigned i=0;i<n;++i)if(p[i]!=(uint8_t)s[i])return 0;return 1;}
static uint32_t crc_byte(uint32_t crc,uint8_t b){
    crc^=(uint32_t)b<<24;
    for(unsigned i=0;i<8;++i)crc=(crc<<1)^((crc&0x80000000u)?0x04c11db7u:0);
    return crc;
}
static int read_page(struct opus_stream *s,int continued){
    uint8_t h[27],buf[256];
    if(s->have_page&&(s->flags&4u))return -1;
    if(s->pos>s->size||s->size-s->pos<27||s->read(s->ctx,s->pos,h,27))return -1;
    if(!match(h,"OggS",4)||h[4]||(h[5]&~7u)||!!(h[5]&1u)!=continued||!h[26])return -1;
    uint32_t serial=le32(h+14),seq=le32(h+18);
    if(!s->have_page){if(!(h[5]&2u)||seq)return -1;s->serial=serial;}
    else if((h[5]&2u)||serial!=s->serial||seq!=s->seq+1u)return -1;
    s->seq=seq;s->flags=h[5];s->granule=le64(h+6);s->segments=h[26];s->segment=0;
    if(s->segments>s->size-s->pos-27||s->read(s->ctx,s->pos+27,s->lace,s->segments))return -1;
    uint32_t bytes=0;for(unsigned i=0;i<s->segments;++i)bytes+=s->lace[i];
    s->body_at=s->pos+27+s->segments;
    if(bytes>s->size-s->body_at)return -1;
    s->page_end=s->body_at+bytes;
    uint32_t want=le32(h+22),crc=0;
    for(unsigned i=0;i<27;++i)crc=crc_byte(crc,(i>=22&&i<26)?0:h[i]);
    for(unsigned i=0;i<s->segments;++i)crc=crc_byte(crc,s->lace[i]);
    for(uint32_t at=s->body_at;at<s->page_end;){
        size_t n=s->page_end-at;if(n>sizeof buf)n=sizeof buf;
        if(s->read(s->ctx,at,buf,n))return -1;
        for(size_t i=0;i<n;++i)crc=crc_byte(crc,buf[i]);
        at+=(uint32_t)n;
    }
    if(crc!=want)return -1;
    s->pos=s->page_end;s->have_page=1;return 0;
}
static int packet(struct opus_stream *s,size_t *len){
    *len=0;int continued=0;
    for(unsigned pages=0;pages<128;){
        if(!s->have_page||s->segment==s->segments){
            if(s->have_page&&(s->flags&4u))return continued?-1:0;
            if(read_page(s,continued))return -1;
            ++pages;
        }
        unsigned n=s->lace[s->segment++];
        if(n>sizeof s->packet-*len||n>s->page_end-s->body_at)return -1;
        if(n&&s->read(s->ctx,s->body_at,s->packet+*len,n))return -1;
        s->body_at+=n;*len+=n;
        if(n<255)return 1;
        continued=1;
    }
    return -1;
}
int shuffle_opus_open(struct opus_stream *s,wav_read_fn read,void *ctx,uint32_t size,void *arena,size_t cap){
    if(!s)return -1;
    s->decoder=0;
    if(!read||!arena||(uintptr_t)arena%_Alignof(max_align_t))return -1;
    s->read=read;s->ctx=ctx;s->size=size;s->pos=0;s->have_page=0;s->finished=0;s->decoded=0;s->frames=0;s->cursor=0;
    size_t n;
    if(packet(s,&n)!=1||n!=19||!match(s->packet,"OpusHead",8)||s->packet[8]!=1||
       s->packet[18]||s->packet[16]||s->packet[17]||s->segment!=s->segments||s->granule!=0)return -1;
    s->channels=s->packet[9];if(s->channels!=1&&s->channels!=2)return -1;
    s->skip=(unsigned)s->packet[10]|(unsigned)s->packet[11]<<8;
    if(packet(s,&n)!=1||n<16||!match(s->packet,"OpusTags",8)||s->segment!=s->segments||s->granule!=0)return -1;
    int bytes=opus_decoder_get_size((int)s->channels);
    if(bytes<=0||(size_t)bytes>cap||opus_decoder_init(arena,48000,(int)s->channels)!=OPUS_OK)return -1;
    s->decoder=arena;return 0;
}
int shuffle_opus_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *channels,uint32_t *rate){
    struct opus_stream *s=ctx;
    if(!got||!channels||!rate)return -1;
    *got=0;*channels=0;*rate=0;
    if(!s||!s->decoder||!out||cap<s->channels)return -1;
    *channels=(uint16_t)s->channels;*rate=48000;
    for(unsigned tries=0;s->cursor==s->frames;++tries){
        if(s->finished)return 0;
        if(tries>=64)return -1;
        size_t n;int r=packet(s,&n);
        if(r!=1||!n)return -1;
        int frames=opus_decode(s->decoder,s->packet,(opus_int32)n,s->pcm,5760,0);
        if(frames<=0||frames>5760)return -1;
        uint64_t end=s->decoded+(unsigned)frames;
        if(end<s->decoded)return -1;
        size_t keep=(size_t)frames;
        int last=s->segment==s->segments;
        if(s->flags&4u){
            if(s->granule==UINT64_MAX||s->granule<s->decoded||s->granule<s->skip)return -1;
            if(s->granule<end)keep=(size_t)(s->granule-s->decoded);
            if(last){
                if(s->granule>end||s->pos!=s->size)return -1;
                s->finished=1;
            }else if(s->granule<end)return -1;
        }else if(last&&s->granule!=UINT64_MAX&&s->granule!=end)return -1;
        s->cursor=s->skip>s->decoded?(size_t)((uint64_t)s->skip-s->decoded):0;
        if(s->cursor>keep)s->cursor=keep;
        s->frames=keep;s->decoded=end;
    }
    size_t n=s->frames-s->cursor;if(n>cap/s->channels)n=cap/s->channels;
    for(size_t i=0;i<n*s->channels;++i)out[i]=s->pcm[s->cursor*s->channels+i];
    s->cursor+=n;*got=n;return 0;
}
