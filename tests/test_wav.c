#include "shuffle/wav.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
struct memory { uint8_t *data; size_t len; int fail; };
static int reader(void *ctx,uint32_t off,uint8_t *dst,size_t n) {
    struct memory *m=ctx;
    if (m->fail || off>m->len || n>m->len-off) return -1;
    memcpy(dst,m->data+off,n); return 0;
}
int main(void) {
    uint8_t bytes[]={
        'R','I','F','F',44,0,0,0,'W','A','V','E',
        'f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,
        'd','a','t','a',8,0,0,0,0,0,0xff,0x7f,0,0x80,0xff,0xff
    };
    struct memory m={bytes,sizeof bytes,0};
    struct wav_stream s; int16_t out[4]; size_t done;
    assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_OK);
    assert(s.sample_rate==44100 && s.channels==2 && s.data_size==8);
    assert(wav_read_frames(&s,out,1,&done)==WAV_OK && done==0);
    assert(wav_read_frames(&s,out,2,&done)==WAV_OK && done==1 && out[0]==0 && out[1]==32767);
    assert(wav_read_frames(&s,out,4,&done)==WAV_OK && done==1 && out[0]==-32768 && out[1]==-1);
    assert(wav_read_frames(&s,out,4,&done)==WAV_OK && done==0);
    for (uint32_t n=0;n<sizeof bytes;++n) assert(wav_open(&s,reader,&m,n)!=WAV_OK);
    bytes[20]=3; assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_UNSUPPORTED); bytes[20]=1;
    bytes[40]=7; assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_INVALID); bytes[40]=8;
    bytes[32]=2; assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_INVALID); bytes[32]=4;
    assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_OK);
    m.fail=1; assert(wav_read_frames(&s,out,4,&done)==WAV_IO && done==0 && s.cursor==0);
    assert(wav_open(&s,reader,&m,sizeof bytes)==WAV_IO);
    puts("WAV streaming tests passed");
    return 0;
}
