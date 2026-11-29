#include "shuffle/aiff.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t file[]={
 'F','O','R','M',0,0,0,50,'A','I','F','F',
 'C','O','M','M',0,0,0,18,0,1,0,0,0,2,0,16,0x40,0x0e,0xac,0x44,0,0,0,0,0,0,
 'S','S','N','D',0,0,0,12,0,0,0,0,0,0,0,0,0x80,0,0x7f,0xff
};
static int reader(void *ctx,uint32_t off,uint8_t *out,size_t n){
 (void)ctx;if(off>sizeof file||n>sizeof file-off)return -1;memcpy(out,file+off,n);return 0;
}
int main(void){
 struct aiff_stream s;int16_t pcm[2];size_t got;uint16_t ch;uint32_t rate;
 /* FORM size excludes first 8 bytes; fixture contains 58 bytes. */
 assert(sizeof file==58);
 assert(aiff_open(&s,reader,0,sizeof file)==WAV_OK);
 assert(!aiff_pull(&s,pcm,2,&got,&ch,&rate)&&got==2&&ch==1&&rate==44100&&pcm[0]==-32768&&pcm[1]==32767);
 assert(!aiff_pull(&s,pcm,2,&got,&ch,&rate)&&got==0);
 for(uint32_t n=0;n<sizeof file;++n)assert(aiff_open(&s,reader,0,n)!=WAV_OK);
 file[25]=3;assert(aiff_open(&s,reader,0,sizeof file)==WAV_INVALID);file[25]=2;
 file[28]=0xc0;assert(aiff_open(&s,reader,0,sizeof file)==WAV_UNSUPPORTED);file[28]=0x40;
 file[49]=1;assert(aiff_open(&s,reader,0,sizeof file)==WAV_INVALID);file[49]=0;
 puts("AIFF bounds, signed PCM and exact sample rate: PASS");return 0;
}
