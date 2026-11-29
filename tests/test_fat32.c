#include "shuffle/fat32.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static FILE *image;
static int reader(void *ctx,uint32_t sector,uint8_t *b){(void)ctx;return fseek(image,(long)sector*512,SEEK_SET)||fread(b,1,512,image)!=512;}
int main(int argc,char **argv){
    assert(argc==3);image=fopen(argv[1],"rb");assert(image);
    assert(!fseek(image,0,SEEK_END));long len=ftell(image);assert(len>0);
    struct fat32 fs;assert(!fat32_mount(&fs,reader,0,0,(uint32_t)(len/512)));
    struct fat_file file;assert(!fat32_find(&fs,"TRACK   WAV",&file));
    FILE *ref=fopen(argv[2],"rb");assert(ref);assert(!fseek(ref,0,SEEK_END));assert((long)file.size==ftell(ref));rewind(ref);
    for(uint32_t off=0;off<file.size;){
        uint8_t a[777],b[777];size_t n=file.size-off;if(n>sizeof a)n=sizeof a;
        assert(!fat32_read(&file,off,a,n));assert(fread(b,1,n,ref)==n);assert(!memcmp(a,b,n));off+=(uint32_t)n;
    }
    uint8_t x;assert(fat32_read(&file,file.size,&x,1));assert(fat32_find(&fs,"MISSING MP3",&file)==1);
    fclose(ref);fclose(image);puts("FAT32 root lookup and file read: exact match");return 0;
}
