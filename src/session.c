#include "shuffle/session.h"
static int scaled_sink(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate){
    struct media_session *s=ctx;
    int16_t scaled[128];
    if((channels!=1&&channels!=2)||frames>128u/channels)return -1;
    struct shuffle_fx trial=s->fx;
    int effect=trial.preset!=FX_PURE&&(rate==44100||rate==48000);
    if(!effect&&s->gain_q15==32768)return s->sink(s->sink_ctx,pcm,frames,channels,rate);
    if(effect&&fx_process(&trial,pcm,scaled,frames,channels,rate))return -1;
    for(size_t i=0;i<frames*channels;++i){
        int32_t value=(int32_t)(effect?scaled[i]:pcm[i])*(int32_t)s->gain_q15;
        scaled[i]=(int16_t)(value/32768);
    }
    int result=s->sink(s->sink_ctx,scaled,frames,channels,rate);
    if(!result&&effect)s->fx=trial;
    return result;
}
int session_init(struct media_session *s,void *arena,size_t size,pcm_sink sink,void *ctx){
    if(!s||!arena||!size||!sink||(uintptr_t)arena%_Alignof(max_align_t))return -1;
    s->arena=arena;s->arena_size=size;s->sink=sink;s->sink_ctx=ctx;
    s->format=MUSIC_UNKNOWN;s->state=SESSION_STOPPED;s->gain_q15=32768;
    return fx_init(&s->fx,FX_PURE);
}
void session_stop(struct media_session *s){
    if(!s)return;
    if(s->format==MUSIC_FLAC)flac_close(&s->codec.flac);
    s->format=MUSIC_UNKNOWN;s->state=SESSION_STOPPED;fx_reset(&s->fx);
}
enum session_result session_open(struct media_session *s,const struct fat_file *file,enum music_format format){
    if(!s||!file||!file->fs||!s->sink)return SESSION_INVALID;
    session_stop(s);
    s->file=*file;
    decoder_pull pull=0;void *ctx=0;
    int result=-1;
    switch(format){
    case MUSIC_WAV:
        result=player_open(&s->player,fat32_read,&s->file,file->size,scaled_sink,s)==WAV_OK?0:-1;
        break;
    case MUSIC_AIFF:
        ctx=&s->codec.aiff;pull=aiff_pull;
        result=aiff_open(ctx,fat32_read,&s->file,file->size)==WAV_OK?0:-1;break;
    case MUSIC_MP3:
        ctx=&s->codec.mp3;pull=mp3_pull;result=mp3_open(ctx,fat32_read,&s->file,file->size);break;
    case MUSIC_FLAC:
        ctx=&s->codec.flac;pull=flac_pull;result=flac_open(ctx,fat32_read,&s->file,file->size,s->arena,s->arena_size);break;
    case MUSIC_OPUS:
        ctx=&s->codec.opus;pull=shuffle_opus_pull;result=shuffle_opus_open(ctx,fat32_read,&s->file,file->size,s->arena,s->arena_size);break;
    default: return SESSION_UNSUPPORTED;
    }
    if(result){s->state=SESSION_FAILED;return SESSION_INVALID;}
    s->format=format;
    if(pull&&player_bind(&s->player,pull,ctx,scaled_sink,s)){
        session_stop(s);s->state=SESSION_FAILED;return SESSION_INVALID;
    }
    s->state=SESSION_PLAYING;return SESSION_OK;
}
int session_pause(struct media_session *s,int pause){
    if(!s)return -1;
    if(s->state==SESSION_PLAYING&&pause){s->state=SESSION_PAUSED;return 0;}
    if(s->state==SESSION_PAUSED&&!pause){s->state=SESSION_PLAYING;return 0;}
    return (s->state==SESSION_PAUSED&&pause)||(s->state==SESSION_PLAYING&&!pause)?0:-1;
}
int session_effect(struct media_session *s,enum fx_preset preset){
    if(!s||s->state==SESSION_FAILED)return -1;
    if((s->state==SESSION_PLAYING||s->state==SESSION_PAUSED)&&s->player.pending)return -1;
    return fx_init(&s->fx,preset);
}
int session_volume(struct media_session *s,unsigned q15){
    if(!s||q15>32768||s->state==SESSION_FAILED)return -1;
    /* Do not change the transformed contents of an already pending sink block. */
    if((s->state==SESSION_PLAYING||s->state==SESSION_PAUSED)&&s->player.pending)return -1;
    s->gain_q15=q15;return 0;
}
enum player_status session_step(struct media_session *s){
    if(!s)return PLAYER_ERROR;
    if(s->state==SESSION_PAUSED)return PLAYER_WAIT;
    if(s->state==SESSION_ENDED)return PLAYER_EOF;
    if(s->state!=SESSION_PLAYING)return PLAYER_ERROR;
    enum player_status r=player_step(&s->player);
    if(r==PLAYER_EOF)s->state=SESSION_ENDED;
    if(r==PLAYER_ERROR)s->state=SESSION_FAILED;
    return r;
}
