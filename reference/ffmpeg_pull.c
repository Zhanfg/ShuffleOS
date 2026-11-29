#include "ffmpeg_pull.h"
#include <errno.h>
#include <string.h>
#include <libavutil/mem.h>
#include <libavutil/channel_layout.h>
static int read_cb(void *ctx,uint8_t *buf,int n){
    struct ref_stream *s=ctx;
    if(n<=0||s->pos>s->size)return AVERROR(EINVAL);
    if((uint32_t)n>s->size-s->pos)n=(int)(s->size-s->pos);
    if(!n)return AVERROR_EOF;
    if(s->read(s->ctx,s->pos,buf,(size_t)n)){s->io_error=1;return AVERROR(EIO);}
    s->pos+=(uint32_t)n;return n;
}
static int64_t seek_cb(void *ctx,int64_t off,int whence){
    struct ref_stream *s=ctx;
    if(whence==AVSEEK_SIZE)return s->size;
    whence&=~AVSEEK_FORCE;
    int64_t base=whence==SEEK_SET?0:whence==SEEK_CUR?s->pos:whence==SEEK_END?s->size:-1;
    if(base<0||off< -base||off>(int64_t)s->size-base)return AVERROR(EINVAL);
    s->pos=(uint32_t)(base+off);return s->pos;
}
static int allowed(enum AVCodecID id){
    return id==AV_CODEC_ID_AAC||id==AV_CODEC_ID_ALAC||id==AV_CODEC_ID_VORBIS||
           id==AV_CODEC_ID_WMAV1||id==AV_CODEC_ID_WMAV2||id==AV_CODEC_ID_APE;
}
void ref_close(struct ref_stream *s){
    if(!s)return;
    swr_free(&s->swr);av_freep(&s->pcm);av_frame_free(&s->frame);av_packet_free(&s->packet);
    avcodec_free_context(&s->codec);avformat_close_input(&s->format);
    if(s->io){av_freep(&s->io->buffer);avio_context_free(&s->io);}
    memset(s,0,sizeof *s);
}
int ref_open(struct ref_stream *s,wav_read_fn read,void *ctx,uint32_t size){
    if(!s)return -1;
    memset(s,0,sizeof *s);
    if(!read||!size)return -1;
    s->read=read;s->ctx=ctx;s->size=size;
    uint8_t *buffer=av_malloc(4096);
    if(!buffer)return -1;
    s->io=avio_alloc_context(buffer,4096,0,s,read_cb,0,seek_cb);
    if(!s->io){av_free(buffer);return -1;}
    s->format=avformat_alloc_context();
    if(!s->format)goto fail;
    s->format->pb=s->io;s->format->flags|=AVFMT_FLAG_CUSTOM_IO;
    s->format->probesize=131072;s->format->max_analyze_duration=2000000;
    s->format->format_whitelist=av_strdup("mov,mp4,m4a,3gp,3g2,mj2,aac,ogg,asf,ape");
    if(!s->format->format_whitelist||avformat_open_input(&s->format,0,0,0)<0||
       avformat_find_stream_info(s->format,0)<0||s->io_error)goto fail;
    const AVCodec *decoder=0;
    s->index=av_find_best_stream(s->format,AVMEDIA_TYPE_AUDIO,-1,-1,&decoder,0);
    if(s->index<0||!decoder||!allowed(decoder->id))goto fail;
    AVCodecParameters *par=s->format->streams[s->index]->codecpar;
    s->codec=avcodec_alloc_context3(decoder);
    if(!s->codec||avcodec_parameters_to_context(s->codec,par)<0)goto fail;
    s->codec->thread_count=1;
    if(avcodec_open2(s->codec,decoder,0)<0)goto fail;
    s->channels=s->codec->ch_layout.nb_channels;s->rate=s->codec->sample_rate;
    if(s->channels<1||s->channels>2||s->rate<1||s->rate>384000)goto fail;
    s->packet=av_packet_alloc();s->frame=av_frame_alloc();
    if(!s->packet||!s->frame)goto fail;
    return 0;
fail:ref_close(s);return -1;
}
static int next_frame(struct ref_stream *s){
    for(unsigned tries=0;tries<4096;++tries){
        int r=avcodec_receive_frame(s->codec,s->frame);
        if(r==AVERROR_EOF)return s->io_error?-1:0;
        if(r==0){
            AVFrame *f=s->frame;
            if(f->sample_rate!=s->rate||f->ch_layout.nb_channels!=s->channels||
               f->nb_samples<=0||f->nb_samples>262144)return -1;
            if(!s->swr){
                AVChannelLayout layout;
                av_channel_layout_default(&layout,s->channels);
                r=swr_alloc_set_opts2(&s->swr,&layout,AV_SAMPLE_FMT_S16,s->rate,
                   &f->ch_layout,(enum AVSampleFormat)f->format,s->rate,0,0);
                av_channel_layout_uninit(&layout);
                if(r<0||swr_init(s->swr)<0)return -1;
            }
            av_fast_malloc(&s->pcm,&s->pcm_bytes,(size_t)f->nb_samples*s->channels*2);
            if(!s->pcm)return -1;
            uint8_t *out[1]={s->pcm};
            r=swr_convert(s->swr,out,f->nb_samples,(const uint8_t**)f->extended_data,f->nb_samples);
            av_frame_unref(f);
            if(r<=0)return -1;
            s->frames=(size_t)r;s->cursor=0;return 1;
        }
        if(r!=AVERROR(EAGAIN)||s->flushed)return -1;
        r=av_read_frame(s->format,s->packet);
        if(r==AVERROR_EOF){
            if(s->io_error||avcodec_send_packet(s->codec,0)<0)return -1;
            s->flushed=1;continue;
        }
        if(r<0)return -1;
        if(s->packet->stream_index==s->index)r=avcodec_send_packet(s->codec,s->packet);
        else r=0;
        av_packet_unref(s->packet);
        if(r<0)return -1;
    }
    return -1;
}
int ref_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *ch,uint32_t *rate){
    struct ref_stream *s=ctx;
    if(!got||!ch||!rate)return -1;
    *got=0;*ch=0;*rate=0;
    if(!s||!s->codec||!out||cap<(size_t)s->channels||s->failed)return -1;
    *ch=(uint16_t)s->channels;*rate=(uint32_t)s->rate;
    if(s->cursor==s->frames){
        int r=next_frame(s);if(r<=0){if(r<0)s->failed=1;return r;}
    }
    size_t n=s->frames-s->cursor;if(n>cap/s->channels)n=cap/s->channels;
    memcpy(out,s->pcm+s->cursor*s->channels*2,n*s->channels*2);
    s->cursor+=n;*got=n;return 0;
}
