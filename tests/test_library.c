#include "shuffle/library.h"
#include "shuffle/player.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *image;
static int read_sector(void *ctx,uint32_t sector,uint8_t *b){(void)ctx;return fseek(image,(long)sector*512,SEEK_SET)||fread(b,1,512,image)!=512;}
struct results {unsigned files,played,unicode;size_t frames;};
static int sink(void *ctx,const int16_t *pcm,size_t n,uint16_t channels,uint32_t rate){
    struct results *r=ctx;assert(pcm&&channels==1&&rate==44100);r->frames+=n;return 0;
}
static int visit(void *ctx,const char *path,enum music_format format,const struct fat_file *file){
    struct results *r=ctx;++r->files;
    assert(format==MUSIC_WAV);
    if(!strcmp(path,"/Music/Album/Long track name.wav")||!strcmp(path,"/Music/Album/Second track.wav")){
        struct player p;struct fat_file f=*file;
        assert(player_open(&p,fat32_read,&f,f.size,sink,r)==WAV_OK);
        enum player_status st;
        do{st=player_step(&p);}while(st==PLAYER_PROGRESS);
        assert(st==PLAYER_EOF);++r->played;
    }
    if(!strcmp(path,"/Music/Album/\xe9\x9f\xb3\xe4\xb9\x90.wav"))++r->unicode;
    return 0;
}
int main(int argc,char **argv){
    assert(argc==2);image=fopen(argv[1],"rb");assert(image);
    assert(!fseek(image,0,SEEK_END));long len=ftell(image);assert(len>0);
    struct fat32 fs;assert(!fat32_mount(&fs,read_sector,0,0,(uint32_t)(len/512)));
    struct results r={0};uint32_t count=0;
    assert(!music_scan(&fs,visit,&r,&count));assert(count==3&&r.files==3&&r.played==2&&r.frames==88200&&r.unicode==1);
    puts("FAT32 LFN UTF-8 recursive index and WAV playback: PASS");fclose(image);return 0;
}
