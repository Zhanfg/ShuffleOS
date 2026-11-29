#include "shuffle/voice.h"
#include <assert.h>
#include <stdio.h>
static FILE *disk;
static int sector(void *ctx,uint32_t at,uint8_t *b){(void)ctx;return fseek(disk,(long)at*512,SEEK_SET)||fread(b,1,512,disk)!=512;}
int main(int argc,char **argv){
    assert(argc==2);disk=fopen(argv[1],"rb");assert(disk);assert(!fseek(disk,0,SEEK_END));long len=ftell(disk);assert(len>0);
    struct fat32 fs;struct fat_file f;assert(!fat32_mount(&fs,sector,0,0,(uint32_t)(len/512)));
    assert(!voice_find(&fs,"/Music/Long track name.wav",&f)&&f.size>4);
    uint8_t head[4];assert(!fat32_read(&f,0,head,4)&&head[0]=='O'&&head[1]=='g'&&head[2]=='g'&&head[3]=='S');
    assert(voice_find(&fs,"/Music/missing.wav",&f)==1);
    fclose(disk);puts("Voice filename association and FAT lookup: PASS");return 0;
}
