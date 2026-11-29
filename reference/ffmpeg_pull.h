#ifndef SHUFFLE_FFMPEG_PULL_H
#define SHUFFLE_FFMPEG_PULL_H
#include "shuffle/wav.h"
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswresample/swresample.h>
/* ARM Linux reference adapter only. Not firmware or a bounded-memory decoder. */
struct ref_stream {
    wav_read_fn read;void *ctx;uint32_t size,pos;
    AVFormatContext *format;AVIOContext *io;AVCodecContext *codec;
    AVPacket *packet;AVFrame *frame;SwrContext *swr;
    uint8_t *pcm;unsigned pcm_bytes;
    size_t frames,cursor;
    int index,channels,rate,flushed,failed,io_error;
};
int ref_open(struct ref_stream *,wav_read_fn,void *,uint32_t);
void ref_close(struct ref_stream *);
int ref_pull(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
