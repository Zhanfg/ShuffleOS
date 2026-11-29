#include "shuffle/rust_core.h"
#include "player_fixture.h"
static unsigned semihost(unsigned op,const void *arg){
    register unsigned r0 __asm__("r0")=op;
    register const void *r1 __asm__("r1")=arg;
    __asm__ volatile("svc 0x123456":"+r"(r0):"r"(r1):"memory","cc");return r0;
}
void *memcpy(void *dst,const void *src,size_t n){
    unsigned char *d=dst;const unsigned char *s=src;
    for(size_t i=0;i<n;++i)d[i]=s[i];
    return dst;
}
void *memset(void *dst,int value,size_t n){
    unsigned char *d=dst;
    for(size_t i=0;i<n;++i)d[i]=(unsigned char)value;
    return dst;
}
void *memmove(void *dst,const void *src,size_t n){
    unsigned char *d=dst;const unsigned char *s=src;
    if(d<=s){for(size_t i=0;i<n;++i)d[i]=s[i];}
    else {while(n){--n;d[n]=s[n];}}return dst;
}
int memcmp(const void *a,const void *b,size_t n){
    const unsigned char *p=a,*q=b;
    for(size_t i=0;i<n;++i)if(p[i]!=q[i])return (int)p[i]-(int)q[i];
    return 0;
}
/* Explicit ARM EABI memory entry points for this no-libc simulator.
 * The soft-float CPU must not depend on a prebuilt vectorized routine. */
void __aeabi_memclr(void *p,size_t n){(void)memset(p,0,n);}
void __aeabi_memclr4(void *p,size_t n){(void)memset(p,0,n);}
void __aeabi_memclr8(void *p,size_t n){(void)memset(p,0,n);}
void __aeabi_memset(void *p,size_t n,int v){(void)memset(p,v,n);}
void __aeabi_memset4(void *p,size_t n,int v){(void)memset(p,v,n);}
void __aeabi_memset8(void *p,size_t n,int v){(void)memset(p,v,n);}
void __aeabi_memcpy(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
void __aeabi_memcpy4(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
void __aeabi_memcpy8(void *d,const void *s,size_t n){(void)memcpy(d,s,n);}
static int lyric(void *ctx,uint32_t ms,const char *p,size_t n){
    unsigned *v=ctx;if(ms!=1230||n!=2||p[0]!='h'||p[1]!='i')return -1;
    ++*v;return 0;
}
extern int shuffle_rs_virtual_selftest(void);
static int test(void){
    semihost(4,"ABI\n");
    if(shuffle_rs_state_size()!=sizeof(struct shuffle_rs_state)||shuffle_rs_fx_size()!=sizeof(struct shuffle_fx)||shuffle_rs_fat_size()!=sizeof(struct fat32))return 10;
    semihost(4,"PROBE\n");
    if(audio_probe((const uint8_t*)"fLaC",4)!=AUDIO_FLAC)return 11;
    semihost(4,"LYRICS\n");
    unsigned n=0;static const char line[]="[00:01.23]hi";
    if(lrc_line(line,sizeof line-1,lyric,&n)||n!=1)return 12;
    semihost(4,"FX_PURE\n");
    struct shuffle_fx fx;int16_t pcm[4]={1000,-1000,100,-100},out[4];
    if(fx_init(&fx,FX_PURE)||fx_process(&fx,pcm,out,2,2,44100)||memcmp(pcm,out,sizeof pcm))return 13;
    semihost(4,"FX_BASS\n");
    if(fx_init(&fx,FX_BASS)||fx_process(&fx,pcm,out,2,2,44100))return 14;
    semihost(4,"PLAYBACK\n");
    if(playback_fixture_test())return 15;
    semihost(4,"VIRTUAL_SYSTEM\n");
    if(shuffle_rs_virtual_selftest())return 16;
    semihost(4,"VIRTUAL_SYSTEM_PASS\n");
    return 0;
}
void sim_main(void){
    unsigned status=(unsigned)test();
    semihost(4,status?"SHUFFLE_SIM_FAIL\n":"SHUFFLE_SIM_PASS\n");
    unsigned args[2]={0x20026,status};semihost(0x20,args);
    for(;;){}
}
