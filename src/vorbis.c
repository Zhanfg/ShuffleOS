#include "shuffle/vorbis.h"
#include <limits.h>
#include <stdio.h>
static size_t read_cb(void *out,size_t size,size_t count,void *ctx){
    struct vorbis_stream *s=ctx;
    if(!size||!count||s->pos>s->size)return 0;
    size_t avail=(s->size-s->pos)/size;if(count>avail)count=avail;
    if(!count)return 0;
    size_t n=size*count;
    if(s->read(s->ctx,s->pos,out,n)){s->io_error=1;return 0;}
    s->pos+=(uint32_t)n;return count;
}
static int seek_cb(void *ctx,ogg_int64_t off,int whence){
    struct vorbis_stream *s=ctx;
    int64_t base;
    if(whence==SEEK_SET)base=0;
    else if(whence==SEEK_CUR)base=s->pos;
    else if(whence==SEEK_END)base=s->size;
    else return -1;
    if(off< -base||off>(int64_t)s->size-base)return -1;
    s->pos=(uint32_t)(base+off);return 0;
}
static long tell_cb(void *ctx){return (long)((struct vorbis_stream*)ctx)->pos;}
int shuffle_vorbis_open(struct vorbis_stream *s,wav_read_fn read,void *ctx,uint32_t size){
    if(!s)return -1;
    s->opened=0;
    if(!read||size<27||size>(uint32_t)INT32_MAX)return -1;
    s->read=read;s->ctx=ctx;s->size=size;s->pos=0;s->io_error=0;
    ov_callbacks callbacks={read_cb,seek_cb,0,tell_cb};
    if(ov_open_callbacks(s,&s->decoder,0,0,callbacks))return -1;
    s->opened=1;
    vorbis_info *info=ov_info(&s->decoder,0);
    if(s->io_error||ov_streams(&s->decoder)!=1||!info||info->channels<1||info->channels>2||
       info->rate<1||info->rate>384000){shuffle_vorbis_close(s);return -1;}
    s->rate=(uint32_t)info->rate;s->channels=(uint16_t)info->channels;return 0;
}
void shuffle_vorbis_close(struct vorbis_stream *s){
    if(s&&s->opened){ov_clear(&s->decoder);s->opened=0;}
}
int shuffle_vorbis_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *ch,uint32_t *rate){
    struct vorbis_stream *s=ctx;
    if(!got||!ch||!rate)return -1;
    *got=0;*ch=0;*rate=0;
    if(!s||!s->opened||!out||cap<s->channels||s->io_error)return -1;
    size_t frames=cap/s->channels;
    if(frames>256)frames=256;
    int bitstream=-1;
    long bytes=ov_read(&s->decoder,(char*)out,(int)(frames*s->channels*2),&bitstream);
    if(bytes<0||s->io_error||(bytes&&bitstream!=0)||bytes%(s->channels*2u))return -1;
    *got=(size_t)bytes/(s->channels*2u);*ch=s->channels;*rate=s->rate;return 0;
}
