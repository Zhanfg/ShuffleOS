#ifndef SHUFFLE_SESSION_H
#define SHUFFLE_SESSION_H
#include "shuffle/library.h"
#include "shuffle/fx.h"
#include "shuffle/player.h"
#include "shuffle/aiff.h"
#include "shuffle/mp3.h"
#include "shuffle/flac.h"
#include "shuffle/opus_stream.h"
/* One stream at a time; codec state is shared and workspace is caller-owned. */
union session_codec {
    struct aiff_stream aiff;
    struct mp3_stream mp3;
    struct flac_stream flac;
    struct opus_stream opus;
};
enum session_state { SESSION_STOPPED, SESSION_PLAYING, SESSION_PAUSED, SESSION_ENDED, SESSION_FAILED };
enum session_result { SESSION_OK, SESSION_UNSUPPORTED, SESSION_INVALID, SESSION_NO_MEMORY };
struct media_session {
    struct player player;
    struct fat_file file;
    union session_codec codec;
    void *arena;
    size_t arena_size;
    pcm_sink sink;
    void *sink_ctx;
    enum music_format format;
    enum session_state state;
    unsigned gain_q15;
    struct shuffle_fx fx;
};
int session_init(struct media_session *,void *,size_t,pcm_sink,void *);
enum session_result session_open(struct media_session *,const struct fat_file *,enum music_format);
void session_stop(struct media_session *);
int session_pause(struct media_session *,int);
int session_effect(struct media_session *,enum fx_preset);
int session_volume(struct media_session *,unsigned);
enum player_status session_step(struct media_session *);
#endif
