#ifndef SHUFFLE_PLAYER_H
#define SHUFFLE_PLAYER_H
#include "shuffle/wav.h"
#include "shuffle/decoder.h"
/* Sink returns 0 when entire block accepted, 1 for backpressure, negative for error. */
typedef int (*pcm_sink)(void *,const int16_t *,size_t,uint16_t,uint32_t);
enum player_status { PLAYER_PROGRESS, PLAYER_WAIT, PLAYER_EOF, PLAYER_ERROR };
struct shuffle_rs_state {
    int16_t pcm[128];
    size_t pending;
    uint16_t channels;
    uint32_t rate;
    int failed,eof;
};
struct player {
    struct wav_stream wav;
    decoder_pull pull;
    void *decoder_ctx;
    pcm_sink sink;
    void *sink_ctx;
    union {
        struct shuffle_rs_state state;
        struct {
    int16_t pcm[128];
    size_t pending;
    uint16_t channels;
    uint32_t rate;
    int failed,eof;
        };
    };
};
int player_bind(struct player *,decoder_pull,void *,pcm_sink,void *);
enum wav_status player_open(struct player *,wav_read_fn,void *,uint32_t,pcm_sink,void *);
enum player_status player_step(struct player *);
#endif
