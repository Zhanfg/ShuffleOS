#include "shuffle/fat32.h"
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int valid(struct fat32 *f,uint32_t c){return c>=2 && c-2<f->clusters;}
static int sector(struct fat32 *f,uint32_t off,uint8_t *b){return off>=f->total?-1:f->read(f->ctx,f->base+off,b);}
int fat32_mount(struct fat32 *f,fat_read_sector read,void *ctx,uint32_t base,uint32_t count){
    uint8_t b[512];
    if(!f||!read||!count||base>UINT32_MAX-(count-1)||read(ctx,base,b))return -1;
    uint32_t total=u32(b+32),reserved=u16(b+14),nfat=b[16],sz=u32(b+36),spc=b[13],root=u32(b+44);
    if(b[510]!=0x55||b[511]!=0xaa||u16(b+11)!=512||!spc||spc>128||(spc&(spc-1))||
       !reserved||!nfat||nfat>2||!sz||!total||total>count||u16(b+17)||u16(b+19)||u16(b+22)||u16(b+42))return -1;
    uint64_t data=(uint64_t)reserved+(uint64_t)nfat*sz;
    if(data>=total)return -1;
    uint32_t clusters=(total-(uint32_t)data)/spc;
    if(clusters<65525||clusters>0x0ffffff5u||(uint64_t)sz*128<clusters+2u)return -1;
    uint16_t flags=u16(b+40);uint32_t active=(flags&128)?flags&15:0;
    if(active>=nfat)return -1;
    struct fat32 tmp={read,ctx,base,total,reserved+active*sz,(uint32_t)data,clusters,root,(uint8_t)spc,0,512,32,0};
    if(!valid(&tmp,root))return -1;
    *f=tmp;return 0;
}
static int next(struct fat32 *f,uint32_t c,uint32_t *out){
    uint8_t b[512];if(!valid(f,c)||sector(f,f->fat+c/128,b))return -1;
    uint32_t v=u32(b+(c%128)*4)&0x0fffffff;
    if(v>=0x0ffffff8)return 1;
    if(!valid(f,v)||v>=0x0ffffff0)return -1;
    *out=v;return 0;
}
static uint32_t cluster_sector(struct fat32 *f,uint32_t c){return f->data+(c-2)*f->spc;}
int fat32_find(struct fat32 *f,const char name[11],struct fat_file *out){
    uint8_t b[512];if(!f||!name||!out||!valid(f,f->root))return -1;
    uint32_t c=f->root;
    /* Explicit directory scan bound; malformed chains cannot loop forever. */
    for(uint32_t hops=0;hops<f->clusters && hops<4096;++hops){
        for(unsigned i=0;i<f->spc;++i){
            if(sector(f,cluster_sector(f,c)+i,b))return -1;
            for(unsigned j=0;j<512;j+=32){
                uint8_t *e=b+j;if(!e[0])return 1;
                if(e[0]==0xe5||e[11]==0x0f||(e[11]&0x18))continue;
                unsigned k=0;while(k<11 && e[k]==(uint8_t)name[k])++k;
                if(k!=11)continue;
                uint32_t first=((uint32_t)u16(e+20)<<16)|u16(e+26),size=u32(e+28);
                first&=0x0fffffff;
                if(size&&!valid(f,first))return -1;
                *out=(struct fat_file){f,first,size};return 0;
            }
        }
        int r=next(f,c,&c);if(r)return r;
    }
    return -1;
}
int fat32_read(void *ctx,uint32_t offset,uint8_t *out,size_t n){
    struct fat_file *file=ctx;
    if(!file||!file->fs||offset>file->size||n>file->size-offset||(!out&&n))return -1;
    if(!n)return 0;
    struct fat32 *f=file->fs;uint32_t c=file->first,bytes=(uint32_t)f->spc*512,skip=offset/bytes;
    if(!valid(f,c)||skip>=f->clusters)return -1;
    /* Detect cycles in the portion traversed, using a bounded Floyd walk. */
    uint32_t slow=c,fast=c;int fast_end=0;uint32_t hops=0;
    for(;;){
        if(hops>=f->clusters)return -1;
        if(!skip){
            uint32_t at=offset%bytes;
            while(n&&at<bytes){
                uint8_t b[512];if(sector(f,cluster_sector(f,c)+at/512,b))return -1;
                size_t take=512-at%512;if(take>n)take=n;
                for(size_t i=0;i<take;++i)out[i]=b[at%512+i];
                out+=take;n-=take;at+=(uint32_t)take;
            }
            if(!n)return 0;
            offset=0;
        }else --skip;
        if(next(f,c,&c))return -1;
        ++hops;
        if(!fast_end){
            int r=next(f,slow,&slow);if(r<0)return -1;if(r>0)fast_end=1;
            for(int i=0;i<2&&!fast_end;++i){r=next(f,fast,&fast);if(r<0)return -1;if(r>0)fast_end=1;}
            if(!fast_end&&slow==fast)return -1;
        }
    }
}
/* VFAT LFN sequence is stored backwards, immediately before its short entry. */
struct lfn {uint16_t chars[260];unsigned expect,total,sum;int active;};
static unsigned short_sum(const uint8_t *e){
    unsigned sum=0;for(unsigned i=0;i<11;++i)sum=(((sum&1u)<<7)|(sum>>1))+e[i],sum&=255u;return sum;
}
static void lfn_part(struct lfn *l,const uint8_t *e){
    static const uint8_t slots[13]={1,3,5,7,9,14,16,18,20,22,24,28,30};
    unsigned seq=e[0]&31u;
    if(e[0]&64u){l->active=seq>=1&&seq<=20;l->total=seq;l->expect=seq;l->sum=e[13];}
    if(!l->active||!seq||seq!=l->expect||(e[0]&160u)||e[12]||u16(e+26)||e[13]!=l->sum){l->active=0;return;}
    for(unsigned i=0;i<13;++i)l->chars[(seq-1)*13+i]=u16(e+slots[i]);
    --l->expect;
}
static int utf8(char *out,size_t cap,size_t *n,uint32_t c){
    if(!c||c=='/'||c=='\\'||c<32||c==127||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return -1;
    unsigned k=c<128?1:c<2048?2:c<65536?3:4;
    if(k>=cap-*n)return -1;
    if(k==1)out[(*n)++]=(char)c;
    else{
        out[(*n)++]=(char)((k==2?0xc0:k==3?0xe0:0xf0)|(c>>(6*(k-1))));
        for(unsigned i=k-1;i>0;--i)out[(*n)++]=(char)(0x80|((c>>(6*(i-1)))&63));
    }
    return 0;
}
static int long_name(struct lfn *l,const uint8_t *e,char *out,size_t cap){
    if(!l->active||l->expect||l->sum!=short_sum(e))return -1;
    size_t n=0;unsigned limit=l->total*13u,ended=0,units=0;
    for(unsigned i=0;i<limit;++i){
        uint32_t c=l->chars[i];
        if(ended){if(c!=0xffff)return -1;continue;}
        if(!c){ended=1;continue;}
        if(c==0xffff||++units>255)return -1;
        if(c>=0xd800&&c<=0xdbff){
            if(++i>=limit||++units>255)return -1;
            uint32_t d=l->chars[i];if(d<0xdc00||d>0xdfff)return -1;
            c=0x10000+((c-0xd800)<<10)+(d-0xdc00);
        }
        if(utf8(out,cap,&n,c))return -1;
    }
    if(!n)return -1;
    out[n]=0;return 0;
}
static int short_name(const uint8_t *e,char *out,size_t cap){
    size_t n=0;unsigned end=8;while(end&&e[end-1]==' ')--end;
    if(!end)return -1;
    for(unsigned i=0;i<end;++i){uint32_t c=e[i];if(i==0&&c==5)c=0xe5;if(c>=128)c=0xfffd;else if((e[12]&8)&&c>='A'&&c<='Z')c+=32;if(utf8(out,cap,&n,c))return -1;}
    end=11;while(end>8&&e[end-1]==' ')--end;
    if(end>8){if(utf8(out,cap,&n,'.'))return -1;for(unsigned i=8;i<end;++i){uint32_t c=e[i];if(c>=128)c=0xfffd;else if((e[12]&16)&&c>='A'&&c<='Z')c+=32;if(utf8(out,cap,&n,c))return -1;}}
    out[n]=0;return 0;
}
struct walker {struct fat32 *fs;fat_visit visit;void *ctx;uint32_t seen;uint32_t ancestors[8];char path[2048];};
static int walk_dir(struct walker *w,uint32_t c,unsigned depth,size_t plen){
    struct fat32 *f=w->fs;uint8_t b[512];struct lfn l={0};
    if(depth>=8||!valid(f,c))return -1;
    for(unsigned j=0;j<depth;++j)if(w->ancestors[j]==c)return -1;
    w->ancestors[depth]=c;
    uint32_t slow=c,fast=c;int fast_end=0;
    for(uint32_t hops=0;hops<f->clusters&&hops<4096;++hops){
        for(unsigned i=0;i<f->spc;++i){
            if(sector(f,cluster_sector(f,c)+i,b))return -1;
            for(unsigned j=0;j<512;j+=32){
                uint8_t *e=b+j;
                if(!e[0])return 0;
                if(e[0]==0xe5){l.active=0;continue;}
                if(e[11]==0x0f){lfn_part(&l,e);continue;}
                if(++w->seen>100000)return -1;
                if((e[11]&8)||e[0]=='.'){l.active=0;continue;}
                if(plen+2>=sizeof w->path)return -1;
                w->path[plen]='/';
                char *name=w->path+plen+1;size_t cap=sizeof w->path-plen-1;
                if(long_name(&l,e,name,cap)&&short_name(e,name,cap)){l.active=0;return -1;}
                l.active=0;
                uint32_t first=(((uint32_t)u16(e+20)<<16)|u16(e+26))&0x0fffffff,size=u32(e+28);
                if(e[11]&16){
                    size_t n=plen+1;while(w->path[n])++n;
                    int r=walk_dir(w,first,depth+1,n);if(r)return r;
                }else{
                    if(size&&!valid(f,first))return -1;
                    struct fat_file file={f,first,size};int r=w->visit(w->ctx,w->path,&file);if(r)return r;
                }
            }
        }
        int r=next(f,c,&c);if(r)return r<0?-1:0;
        if(!fast_end){
            r=next(f,slow,&slow);if(r<0)return -1;if(r>0)fast_end=1;
            for(int i=0;i<2&&!fast_end;++i){r=next(f,fast,&fast);if(r<0)return -1;if(r>0)fast_end=1;}
            if(!fast_end&&slow==fast)return -1;
        }
    }
    return -1;
}
int fat32_walk(struct fat32 *fs,fat_visit visit,void *ctx){
    if(!fs||!visit)return -1;
    struct walker w={0};w.fs=fs;w.visit=visit;w.ctx=ctx;
    return walk_dir(&w,fs->root,0,0);
}

