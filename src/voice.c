#include "shuffle/voice.h"
struct lookup{const char *base;struct fat_file file;int found;};
static unsigned fold(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int prefix(const char *p,const char *q){while(*q){if(!*p||fold((unsigned char)*p++)!=fold((unsigned char)*q++))return 0;}return 1;}
static int visit(void *ctx,const char *path,const struct fat_file *file){
    struct lookup *s=ctx;
    if(!prefix(path,"/Voice/"))return 0;
    const char *p=path+7,*q=s->base;
    while(*q&&*p&&fold((unsigned char)*q)==fold((unsigned char)*p)){++q;++p;}
    if(*q||!prefix(p,".opus")||p[5])return 0;
    if(s->found)return -1;
    s->file=*file;s->found=1;return 0;
}
int voice_find(struct fat32 *fs,const char *music,struct fat_file *out){
    if(!fs||!music||!out)return -1;
    const char *base=music;
    for(const char *p=music;*p;++p)if(*p=='/')base=p+1;
    if(!*base)return -1;
    struct lookup s={base,{0},0};
    int r=fat32_walk(fs,visit,&s);if(r)return -1;
    if(!s.found)return 1;
    *out=s.file;return 0;
}
