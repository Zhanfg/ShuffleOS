#include "shuffle/player.h"

static int wav_pull(void *ctx,int16_t *out,size_t cap,size_t *got,uint16_t *channels,uint32_t *rate)
{
    struct wav_stream *w=ctx;
    *channels=w->channels; *rate=w->sample_rate;
    return wav_read_frames(w,out,cap,got)==WAV_OK?0:-1;
}
int player_bind(struct player *p,decoder_pull pull,void *ctx,pcm_sink sink,void *sink_ctx)
{
    if (!p) return -1;
    p->state=(struct shuffle_rs_state){0};
    p->failed=1;
    if (!pull || !sink) return -1;
    p->pull=pull; p->decoder_ctx=ctx; p->sink=sink; p->sink_ctx=sink_ctx;
    p->failed=0; return 0;
}
enum wav_status player_open(struct player *p,wav_read_fn read,void *ctx,
                            uint32_t size,pcm_sink sink,void *sink_ctx)
{
    if (!p) return WAV_INVALID;
    p->failed=1; p->pending=0;
    if (!sink) return WAV_INVALID;
    enum wav_status status=wav_open(&p->wav,read,ctx,size);
    if (status!=WAV_OK) return status;
    return player_bind(p,wav_pull,&p->wav,sink,sink_ctx)==0?WAV_OK:WAV_INVALID;
}
#ifdef SHUFFLE_RUST_CORE
#include "shuffle/rust_core.h"
enum player_status player_step(struct player *p){
    if(!p||p->failed||!p->sink||!p->pull)return PLAYER_ERROR;
    return (enum player_status)shuffle_rs_step(&p->state,p->pull,p->decoder_ctx,p->sink,p->sink_ctx);
}
#else
enum player_status player_step(struct player *p)
{
    if (!p || p->failed || !p->sink || !p->pull) return PLAYER_ERROR;
    if (p->eof) return PLAYER_EOF;
    if (!p->pending) {
        size_t got=0; uint16_t channels=0; uint32_t rate=0;
        size_t cap=sizeof p->pcm/sizeof p->pcm[0];
        if (p->pull(p->decoder_ctx,p->pcm,cap,&got,&channels,&rate)!=0 ||
            (got && ((channels!=1 && channels!=2) || !rate || got>cap/channels))) {
            p->failed=1; return PLAYER_ERROR;
        }
        if (!got) { p->eof=1; return PLAYER_EOF; }
        p->pending=got; p->channels=channels; p->rate=rate;
    }
    int result=p->sink(p->sink_ctx,p->pcm,p->pending,p->channels,p->rate);
    if (result==1) return PLAYER_WAIT;
    if (result!=0) { p->failed=1; return PLAYER_ERROR; }
    p->pending=0; return PLAYER_PROGRESS;
}

#endif
