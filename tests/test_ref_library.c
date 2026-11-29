#include "shuffle/library.h"
#include "shuffle/player.h"
#include "ffmpeg_pull.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *disk;
static int read_sector(void *ctx,uint32_t at,uint8_t *b){(void)ctx;return fseek(disk,(long)at*512,SEEK_SET)||fread(b,1,512,disk)!=512;}
struct result {unsigned count;FILE *out;size_t frames,limit;uint32_t rate;uint16_t channels;};
static int sink(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate){
    struct result *r=ctx;
    if(r->frames){assert(r->rate==rate&&r->channels==channels);}
    r->rate=rate;r->channels=channels;
    if(frames>r->limit-r->frames)frames=r->limit-r->frames;
    if(fwrite(pcm,2,frames*channels,r->out)!=frames*channels)return -1;
    r->frames+=frames;return 0;
}
static int visit(void *ctx,const char *path,enum music_format format,const struct fat_file *file){
    struct result *r=ctx;struct ref_stream ref;struct fat_file f=*file;struct player p;
    const char *name=strrchr(path,'/');assert(name&&name[1]);++name;
    char out[256];assert(snprintf(out,sizeof out,"build/reference/%s.pcm",name)>0);
    r->out=fopen(out,"wb");assert(r->out);r->frames=0;r->limit=format==MUSIC_APE?44100:SIZE_MAX;
    assert(!ref_open(&ref,fat32_read,&f,f.size));assert(!player_bind(&p,ref_pull,&ref,sink,r));
    enum player_status st=PLAYER_PROGRESS;unsigned steps=0;
    while((st==PLAYER_PROGRESS||st==PLAYER_WAIT)&&r->frames<r->limit){assert(++steps<100000);st=player_step(&p);}
    assert(st==PLAYER_EOF||r->frames==r->limit);assert(r->frames>0&&r->channels==2&&r->rate==44100);
    assert(!fclose(r->out));ref_close(&ref);++r->count;
    printf("%s: %zu PCM frames through FAT and player\n",path,r->frames);return 0;
}
int main(int argc,char **argv){
    assert(argc==2);disk=fopen(argv[1],"rb");assert(disk);assert(!fseek(disk,0,SEEK_END));
    long len=ftell(disk);assert(len>0);struct fat32 fs;assert(!fat32_mount(&fs,read_sector,0,0,(uint32_t)(len/512)));
    struct result r={0};uint32_t n=0;assert(!music_scan(&fs,visit,&r,&n));assert(n==6&&r.count==6);
    fclose(disk);puts("Extended codecs from one FAT32 image through common player: PASS");return 0;
}
