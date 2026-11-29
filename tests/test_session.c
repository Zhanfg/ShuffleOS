#include "shuffle/session.h"
#include <assert.h>
#include <stdio.h>
static FILE *disk;
static int sector(void *ctx,uint32_t at,uint8_t *b){(void)ctx;return fseek(disk,(long)at*512,SEEK_SET)||fread(b,1,512,disk)!=512;}
static struct media_session session;
static _Alignas(max_align_t) unsigned char arena[262144];
struct result {unsigned seen,played,unsupported,blocked;size_t frames;uint32_t rate;uint16_t channels;int nonzero;};
static int output(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate){
    struct result *r=ctx;
    if(!r->blocked){r->blocked=1;return 1;}
    if(r->frames)assert(r->rate==rate&&r->channels==channels);
    r->rate=rate;r->channels=channels;r->frames+=frames;
    for(size_t i=0;i<frames*channels;++i)if(pcm[i])r->nonzero=1;
    return 0;
}
static int visit(void *ctx,const char *path,enum music_format format,const struct fat_file *file){
    struct result *r=ctx;
    ++r->seen;r->blocked=0;r->frames=0;r->nonzero=0;
    enum session_result rc=session_open(&session,file,format);
    if(format==MUSIC_ALAC_OR_AAC){assert(rc==SESSION_UNSUPPORTED);++r->unsupported;return 0;}
    assert(rc==SESSION_OK);
    assert(!session_pause(&session,1)&&session_step(&session)==PLAYER_WAIT&&r->frames==0);
    assert(!session_pause(&session,0));
    assert(!session_volume(&session,16384));
    assert(!session_effect(&session,FX_ELECTRONIC));
    assert(session_step(&session)==PLAYER_WAIT&&r->frames==0);
    assert(session_volume(&session,32768)!=0);
    assert(session_effect(&session,FX_PURE)!=0);
    enum player_status st=PLAYER_PROGRESS;
    unsigned steps=0;
    while(st==PLAYER_PROGRESS||st==PLAYER_WAIT){assert(++steps<100000);st=session_step(&session);}
    assert(st==PLAYER_EOF&&session_step(&session)==PLAYER_EOF&&r->nonzero&&r->frames>0);
    assert(r->rate==(format==MUSIC_OPUS?48000u:44100u)&&r->channels==2);
    printf("%s: %zu PCM frames at %u Hz\n",path,r->frames,r->rate);
    session_stop(&session);++r->played;return 0;
}
int main(int argc,char **argv){
    assert(argc==2);disk=fopen(argv[1],"rb");assert(disk);assert(!fseek(disk,0,SEEK_END));
    long len=ftell(disk);assert(len>0);
    struct fat32 fs;assert(!fat32_mount(&fs,sector,0,0,(uint32_t)(len/512)));
    struct result r={0};uint32_t count=0;
    assert(!session_init(&session,arena,sizeof arena,output,&r));
    assert(!music_scan(&fs,visit,&r,&count));assert(count==6&&r.seen==6&&r.played==5&&r.unsupported==1);
    printf("5 native codec paths through FAT32 and common session: PASS; state %zu bytes, arena %zu bytes\n",sizeof session,sizeof arena);
    fclose(disk);return 0;
}
