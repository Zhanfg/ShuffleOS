#ifndef SHUFFLE_PLAYER_H
#define SHUFFLE_PLAYER_H
#include "shuffle/wav.h"
/* Sink returns 0 when entire block accepted, 1 for backpressure, negative for error. */
typedef int (*pcm_sink)(void *, const int16_t *, size_t, uint16_t, uint32_t);
enum player_status { PLAYER_PROGRESS, PLAYER_WAIT, PLAYER_EOF, PLAYER_ERROR };
struct player {
    struct wav_stream wav;
    pcm_sink sink;
    void *sink_ctx;
    int16_t pcm[128];
    size_t pending;
    int failed;
};
enum wav_status player_open(struct player *, wav_read_fn, void *, uint32_t, pcm_sink, void *);
enum player_status player_step(struct player *);
#endif
