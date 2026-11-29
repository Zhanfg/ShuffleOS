#include "preview.h"
extern "C" {
#include "shuffle/fx.h"
}
#include <algorithm>
#include <cstring>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libavutil/mem.h>
}
namespace {
struct Decode {
    AVFormatContext *fmt=nullptr;
    AVCodecContext *dec=nullptr;
    AVPacket *pkt=nullptr;
    AVFrame *frame=nullptr;
    SwrContext *swr=nullptr;
    ~Decode(){swr_free(&swr);av_frame_free(&frame);av_packet_free(&pkt);avcodec_free_context(&dec);avformat_close_input(&fmt);}
};
}
extern "C" int shuffle_preview(const char *source,int preset,int16_t *pcm,size_t capacity,size_t *samples){
    if(!samples)return -1;
    *samples=0;
    if(!source||!pcm||capacity<2||capacity>48000u*2*30||capacity%2||preset<0||preset>4)return -1;
    Decode d;
    d.fmt=avformat_alloc_context();if(!d.fmt)return -1;
    d.fmt->protocol_whitelist=av_strdup("file");
    d.fmt->format_whitelist=av_strdup("wav,aiff,flac,mp3,mov,mp4,m4a,3gp,3g2,mj2,aac,ogg,asf,ape");
    d.fmt->probesize=1048576;d.fmt->max_analyze_duration=3000000;
    if(!d.fmt->protocol_whitelist||!d.fmt->format_whitelist||avformat_open_input(&d.fmt,source,nullptr,nullptr)<0||avformat_find_stream_info(d.fmt,nullptr)<0)return -1;
    const AVCodec *codec=nullptr;
    int index=av_find_best_stream(d.fmt,AVMEDIA_TYPE_AUDIO,-1,-1,&codec,0);
    if(index<0||!codec)return -1;
    d.dec=avcodec_alloc_context3(codec);
    if(!d.dec||avcodec_parameters_to_context(d.dec,d.fmt->streams[index]->codecpar)<0)return -1;
    d.dec->thread_count=1;
    if(avcodec_open2(d.dec,codec,nullptr)<0||d.dec->ch_layout.nb_channels<1||d.dec->ch_layout.nb_channels>2||d.dec->sample_rate<=0)return -1;
    AVChannelLayout stereo=AV_CHANNEL_LAYOUT_STEREO;
    if(swr_alloc_set_opts2(&d.swr,&stereo,AV_SAMPLE_FMT_S16,48000,&d.dec->ch_layout,d.dec->sample_fmt,d.dec->sample_rate,0,nullptr)<0||swr_init(d.swr)<0)return -1;
    d.pkt=av_packet_alloc();d.frame=av_frame_alloc();if(!d.pkt||!d.frame)return -1;
    bool eof=false;
    while(*samples<capacity){
        int r=avcodec_receive_frame(d.dec,d.frame);
        if(r==AVERROR_EOF)break;
        if(r==AVERROR(EAGAIN)){
            if(eof)return -1;
            r=av_read_frame(d.fmt,d.pkt);
            if(r==AVERROR_EOF){eof=true;if(avcodec_send_packet(d.dec,nullptr)<0)return -1;continue;}
            if(r<0)return -1;
            if(d.pkt->stream_index==index)r=avcodec_send_packet(d.dec,d.pkt);else r=0;
            av_packet_unref(d.pkt);if(r<0)return -1;continue;
        }
        if(r<0||d.frame->sample_rate!=d.dec->sample_rate||d.frame->format!=d.dec->sample_fmt||d.frame->ch_layout.nb_channels!=d.dec->ch_layout.nb_channels)return -1;
        uint8_t *out[]={reinterpret_cast<uint8_t*>(pcm+*samples)};
        int n=swr_convert(d.swr,out,int((capacity-*samples)/2),(const uint8_t**)d.frame->extended_data,d.frame->nb_samples);
        av_frame_unref(d.frame);if(n<0)return -1;*samples+=size_t(n)*2;
    }
    while(*samples<capacity){
        uint8_t *out[]={reinterpret_cast<uint8_t*>(pcm+*samples)};
        int n=swr_convert(d.swr,out,int((capacity-*samples)/2),nullptr,0);
        if(n<0)return -1;if(!n)break;*samples+=size_t(n)*2;
    }
    struct shuffle_fx fx;
    if(fx_init(&fx,(enum fx_preset)preset))return -1;
    for(size_t i=0;i<*samples;i+=128){
        size_t n=std::min(size_t(128),*samples-i);
        if(fx_process(&fx,pcm+i,pcm+i,n/2,2,48000))return -1;
    }
    return *samples?0:-1;
}
