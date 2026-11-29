#include "shuffle/player.h"

enum wav_status player_open(struct player *p, wav_read_fn read, void *ctx,
                            uint32_t size, pcm_sink sink, void *sink_ctx)
{
    if (!p || !sink) return WAV_INVALID;
    p->failed=1; p->pending=0;
    enum wav_status status=wav_open(&p->wav,read,ctx,size);
    if (status!=WAV_OK) return status;
    p->sink=sink; p->sink_ctx=sink_ctx; p->failed=0;
    return WAV_OK;
}

enum player_status player_step(struct player *p)
{
    if (!p || p->failed || !p->sink) return PLAYER_ERROR;
    if (!p->pending) {
        size_t got=0;
        if (wav_read_frames(&p->wav,p->pcm,sizeof p->pcm/sizeof p->pcm[0],&got)!=WAV_OK) {
            p->failed=1; return PLAYER_ERROR;
        }
        if (!got) return PLAYER_EOF;
        p->pending=got;
    }
    int result=p->sink(p->sink_ctx,p->pcm,p->pending,p->wav.channels,p->wav.sample_rate);
    if (result==1) return PLAYER_WAIT;
    if (result!=0) { p->failed=1; return PLAYER_ERROR; }
    p->pending=0;
    return PLAYER_PROGRESS;
}
