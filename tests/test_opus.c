#include "shuffle/opus_stream.h"
#include "shuffle/player.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
struct input { FILE *file; };
static int reader(void *ctx,uint32_t pos,uint8_t *out,size_t n) {
    FILE *f=((struct input*)ctx)->file;
    return fseek(f,(long)pos,SEEK_SET)!=0 || fread(out,1,n,f)!=n;
}
struct output { FILE *file; size_t frames; unsigned rate,channels,waits; };
static int sink(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate) {
    struct output *o=ctx;
    if (!o->waits) { o->waits=1; return 1; }
    if (o->frames && (o->rate!=rate || o->channels!=channels)) return -1;
    o->rate=rate; o->channels=channels; o->frames+=frames;
    for (size_t i=0;i<frames*channels;++i) {
        uint16_t u=(uint16_t)pcm[i];
        if (fputc(u&255,o->file)==EOF || fputc(u>>8,o->file)==EOF) return -1;
    }
    return 0;
}
static struct opus_stream stream;
static _Alignas(max_align_t) unsigned char arena[131072];
int main(int argc,char **argv) {
    assert(argc==5 || argc==3);
    struct input in={fopen(argv[1],"rb")}; assert(in.file);
    assert(fseek(in.file,0,SEEK_END)==0);
    long size=ftell(in.file); assert(size>0 && (unsigned long)size<=UINT32_MAX);
    if(argc==3){assert(shuffle_opus_open(&stream,reader,&in,(uint32_t)size,arena,sizeof arena)!=0);fclose(in.file);puts("Invalid Ogg CRC rejected");return 0;}
    struct output out={fopen(argv[2],"wb"),0,0,0,0}; assert(out.file);
    struct player p;
    assert(shuffle_opus_open(&stream,reader,&in,(uint32_t)size,arena,sizeof arena)==0);
    assert(player_bind(&p,shuffle_opus_pull,&stream,sink,&out)==0);
    enum player_status status=PLAYER_PROGRESS;
    unsigned steps=0;
    while (status==PLAYER_PROGRESS || status==PLAYER_WAIT) {
        assert(++steps<100000);
        status=player_step(&p);
    }
    assert(status==PLAYER_EOF && player_step(&p)==PLAYER_EOF);
    assert(out.frames>0 && out.rate==(unsigned)atoi(argv[3]) && out.channels==(unsigned)atoi(argv[4]));
    assert(fclose(out.file)==0); fclose(in.file);
    printf("Opus: %zu frames, %u Hz, %u channels; workspace %zu bytes\n",out.frames,out.rate,out.channels,sizeof stream+(size_t)opus_decoder_get_size((int)out.channels));
    return 0;
}
