#ifndef SHUFFLE_PLAYER_FIXTURE_H
#define SHUFFLE_PLAYER_FIXTURE_H
#include <stddef.h>
#include <stdint.h>
static const uint8_t fixture[]={
    'R','I','F','F',44,0,0,0,'W','A','V','E',
    'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,
    'd','a','t','a',8,0,0,0,0,0,0xff,0x7f,0,0x80,0xff,0xff
};
static int fixture_read(void *ctx,uint32_t off,uint8_t *dst,size_t n) {
    (void)ctx;
    if (off>sizeof fixture || n>sizeof fixture-off) return -1;
    for (size_t i=0;i<n;++i) dst[i]=fixture[off+i];
    return 0;
}
struct fixture_sink { unsigned calls, accepted; int error; };
static int fixture_write(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate) {
    struct fixture_sink *s=ctx;
    if (frames!=2 || channels!=2 || rate!=44100 || pcm[0]!=0 || pcm[1]!=32767 ||
        pcm[2]!=-32768 || pcm[3]!=-1) return -1;
    ++s->calls;
    if (s->error) return -1;
    if (s->calls==1) return 1;
    ++s->accepted; return 0;
}
static int playback_fixture_test(void) {
    struct player p;
    struct fixture_sink s={0,0,0};
    if (player_open(&p,fixture_read,0,sizeof fixture,fixture_write,&s)!=WAV_OK) return 1;
    if (player_step(&p)!=PLAYER_WAIT || s.accepted!=0 || p.pending!=2) return 2;
    if (player_step(&p)!=PLAYER_PROGRESS || s.accepted!=1 || p.pending!=0) return 3;
    if (player_step(&p)!=PLAYER_EOF || player_step(&p)!=PLAYER_EOF || s.calls!=2) return 4;
    s.error=1;
    if (player_open(&p,fixture_read,0,sizeof fixture,fixture_write,&s)!=WAV_OK) return 5;
    if (player_step(&p)!=PLAYER_ERROR || player_step(&p)!=PLAYER_ERROR) return 6;
    return 0;
}
#endif
