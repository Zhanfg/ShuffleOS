#include "shuffle/library.h"
#ifdef SHUFFLE_RUST_CORE
#include "shuffle/rust_core.h"
enum music_format music_classify(const char *path,const uint8_t *p,size_t n){
    return (enum music_format)shuffle_rs_classify(path,p,n);
}
#else
static int eq(const uint8_t *p,const char *s,size_t n){for(size_t i=0;i<n;++i)if(p[i]!=(uint8_t)s[i])return 0;return 1;}
static int ext(const char *path,const char *suffix){
    const char *p=0;
    for(;*path;++path)if(*path=='.')p=path+1;else if(*path=='/')p=0;
    if(!p)return 0;
    while(*p&&*suffix){unsigned c=(unsigned char)*p++;if(c>='A'&&c<='Z')c+=32;if(c!=(unsigned char)*suffix++)return 0;}
    return !*p&&!*suffix;
}
enum music_format music_classify(const char *path,const uint8_t *p,size_t n){
    if(!path||!p)return MUSIC_UNKNOWN;
    if(n>=4&&eq(p,"fLaC",4))return MUSIC_FLAC;
    if(n>=12&&eq(p,"RIFF",4)&&eq(p+8,"WAVE",4))return MUSIC_WAV;
    if(n>=12&&eq(p,"FORM",4)&&eq(p+8,"AIFF",4))return MUSIC_AIFF;
    if(n>=8&&eq(p+4,"ftyp",4))return MUSIC_ALAC_OR_AAC;
    if(n>=4&&eq(p,"MAC ",4))return MUSIC_APE;
    if(n>=16&&p[0]==0x30&&p[1]==0x26&&p[2]==0xb2&&p[3]==0x75&&p[4]==0x8e&&p[5]==0x66&&p[6]==0xcf&&p[7]==0x11&&p[8]==0xa6&&p[9]==0xd9&&p[10]==0&&p[11]==0xaa&&p[12]==0&&p[13]==0x62&&p[14]==0xce&&p[15]==0x6c)return MUSIC_WMA;
    if(n>=28&&eq(p,"OggS",4)&&p[4]==0&&p[26]&&n>=27u+p[26]){
        size_t at=27u+p[26];
        if(n-at>=8&&eq(p+at,"OpusHead",8))return MUSIC_OPUS;
        if(n-at>=7&&p[at]==1&&eq(p+at+1,"vorbis",6))return MUSIC_VORBIS;
    }
    if(n>=2&&p[0]==255&&(p[1]&0xf6)==0xf0)return MUSIC_AAC;
    if((n>=3&&eq(p,"ID3",3))||(n>=2&&p[0]==255&&(p[1]&0xe0)==0xe0)){
        if(ext(path,"aac"))return MUSIC_AAC;
        if(ext(path,"mp3"))return MUSIC_MP3;
    }
    return MUSIC_UNKNOWN;
}
#endif
struct scan_ctx {music_visit visit;void *ctx;uint32_t count;};
static int entry(void *ctx,const char *path,const struct fat_file *file){
    struct scan_ctx *s=ctx;
    /* Root Voice is reserved for short prompts, not ordinary music. */
    const char *prefix="/voice/";
    unsigned i=0;
    for(;prefix[i]&&path[i];++i){
        char c=path[i];if(c>='A'&&c<='Z')c=(char)(c+32);
        if(c!=prefix[i])break;
    }
    if(!prefix[i])return 0;
    uint8_t head[512];size_t n=file->size<sizeof head?file->size:sizeof head;
    if(n&&fat32_read((void*)file,0,head,n))return -1;
    enum music_format format=music_classify(path,head,n);
    if(format==MUSIC_UNKNOWN)return 0;
    if(s->count==UINT32_MAX)return -1;
    ++s->count;
    return s->visit(s->ctx,path,format,file);
}
int music_scan(struct fat32 *fs,music_visit visit,void *ctx,uint32_t *count){
    if(!fs||!visit||!count)return -1;
    struct scan_ctx s={visit,ctx,0};
    int r=fat32_walk(fs,entry,&s);
    *count=s.count;return r;
}
