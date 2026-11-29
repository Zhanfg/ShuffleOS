/* ARM bare-metal codec test. Semihosting is strictly the virtual fixture I/O. */
#include "shuffle/session.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
static unsigned semihost(unsigned op,const void *arg){
    register unsigned r0 __asm__("r0")=op;
    register const void *r1 __asm__("r1")=arg;
    __asm__ volatile("svc 0x123456":"+r"(r0):"r"(r1):"memory","cc");return r0;
}
static unsigned open_file(const char *path,unsigned mode){
    unsigned args[3]={(unsigned)(uintptr_t)path,mode,(unsigned)strlen(path)};
    return semihost(1,args);
}
static int close_file(unsigned h){return semihost(2,&h)!=0;}
static int write_file(unsigned h,const void *p,size_t n){
    unsigned args[3]={h,(unsigned)(uintptr_t)p,(unsigned)n};return semihost(5,args)!=0;
}
static unsigned disk;
#ifdef SHUFFLE_NATIVE_MEDIA
static int sector_native(void *ctx,uint32_t at,uint8_t *b,size_t bytes){
    (void)ctx;
    if(bytes!=4096||at>UINT32_MAX/4096u)return -1;
    unsigned seek[2]={disk,at*4096u};if(semihost(10,seek))return -1;
    unsigned read_args[3]={disk,(unsigned)(uintptr_t)b,(unsigned)bytes};
    return semihost(6,read_args)!=0?-1:0;
}
#else
static int sector(void *ctx,uint32_t at,uint8_t *b){
    (void)ctx;
    unsigned seek[2]={disk,at*512u};if(semihost(10,seek))return -1;
    unsigned read_args[3]={disk,(unsigned)(uintptr_t)b,512};
    return semihost(6,read_args)!=0?-1:0;
}
#endif
static struct media_session session;
static _Alignas(max_align_t) unsigned char arena[262144];
struct result {unsigned handle,played,unsupported,blocked;size_t frames;uint32_t rate;uint16_t channels;};
static int sink(void *ctx,const int16_t *pcm,size_t frames,uint16_t channels,uint32_t rate){
    struct result *r=ctx;
    if(!r->blocked){r->blocked=1;return 1;}
    if(r->frames&&(r->rate!=rate||r->channels!=channels))return -1;
    r->rate=rate;r->channels=channels;r->frames+=frames;
    return write_file(r->handle,pcm,frames*channels*2);
}
static const char *output_name(enum music_format f){
    switch(f){
    case MUSIC_WAV:return "build/bare-wav.pcm";
    case MUSIC_AIFF:return "build/bare-aiff.pcm";
    case MUSIC_MP3:return "build/bare-mp3.pcm";
    case MUSIC_FLAC:return "build/bare-flac.pcm";
    case MUSIC_OPUS:return "build/bare-opus.pcm";
    default:return 0;
    }
}
static int visit(void *ctx,const char *path,enum music_format format,const struct fat_file *file){
    struct result *r=ctx;
    const char *out=output_name(format);(void)path;
    enum session_result rc=session_open(&session,file,format);
    if(!out){if(rc!=SESSION_UNSUPPORTED)return -1;++r->unsupported;return 0;}
    if(rc!=SESSION_OK)return -1;
    r->handle=open_file(out,5);if(r->handle==UINT32_MAX)return -1;
    r->frames=0;r->rate=0;r->channels=0;r->blocked=0;
    if(session_pause(&session,1)||session_step(&session)!=PLAYER_WAIT||session_pause(&session,0))return -1;
    enum player_status state=PLAYER_PROGRESS;
    for(unsigned i=0;i<5000&&(state==PLAYER_PROGRESS||state==PLAYER_WAIT);++i)state=session_step(&session);
    int error=close_file(r->handle);
    if(error||state!=PLAYER_EOF||!r->frames||r->channels!=2||r->rate!=(format==MUSIC_OPUS?48000u:44100u))return -1;
    session_stop(&session);++r->played;semihost(4,out);semihost(4," PASS\n");return 0;
}
/* Decoder paths use caller-owned arena and stack. Refuse hidden heap use. */
static volatile unsigned heap_calls;
void *_sbrk(ptrdiff_t increment){(void)increment;++heap_calls;errno=ENOMEM;return (void *)-1;}
void *malloc(size_t n){(void)n;++heap_calls;return 0;}
void *calloc(size_t n,size_t s){(void)n;(void)s;++heap_calls;return 0;}
void *realloc(void *p,size_t n){(void)p;(void)n;++heap_calls;return 0;}
void free(void *p){(void)p;}
/* Bytewise memory operations avoid implementation-specific unaligned access. */
void *memcpy(void *d,const void *s,size_t n){unsigned char *a=d;const unsigned char *b=s;while(n--)*a++=*b++;return d;}
void *memset(void *d,int v,size_t n){unsigned char *a=d;while(n--)*a++=(unsigned char)v;return d;}
void *memmove(void *d,const void *s,size_t n){unsigned char *a=d;const unsigned char *b=s;if((uintptr_t)a<=(uintptr_t)b){while(n--)*a++=*b++;}else while(n){--n;a[n]=b[n];}return d;}
int memcmp(const void *a,const void *b,size_t n){const unsigned char *p=a,*q=b;while(n--){if(*p!=*q)return (int)*p-(int)*q;++p;++q;}return 0;}
static void exit_sim(unsigned status){
    semihost(4,status?"BARE_CODECS_FAIL\n":"BARE_CODECS_PASS\n");
    unsigned args[2]={0x20026,status};semihost(0x20,args);for(;;){}
}
void abort(void){exit_sim(99);for(;;){}}
void __assert_func(const char *file,int line,const char *func,const char *expr){
    (void)line;(void)func;semihost(4,file);semihost(4,": ");semihost(4,expr);semihost(4,"\n");abort();
}
void sim_main(void){
    disk=open_file("build/codec.img",1);if(disk==UINT32_MAX)exit_sim(1);
    unsigned bytes=semihost(12,&disk);
    if(bytes==UINT32_MAX||bytes%512)exit_sim(2);
    struct fat32 fs;
#ifdef SHUFFLE_NATIVE_MEDIA
    if(bytes%4096||fat_mount_native(&fs,sector_native,0,0,bytes/4096,4096)||fs.kind!=16||fs.bps!=4096)exit_sim(3);
    semihost(4,"NATIVE_FAT16_4096_PASS\n");
#else
    if(fat32_mount(&fs,sector,0,0,bytes/512))exit_sim(3);
#endif
    struct result r={0};uint32_t count=0;
    if(session_init(&session,arena,sizeof arena,sink,&r))exit_sim(4);
    if(music_scan(&fs,visit,&r,&count)||count!=6||r.played!=5||r.unsupported!=1||heap_calls||close_file(disk))exit_sim(5);
    semihost(4,"Five formats, Rust player/FAT/FX, caller arena, zero heap requests\n");
    exit_sim(0);
}
