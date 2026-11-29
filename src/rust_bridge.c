/* Select this bridge instead of C audio_probe, lyrics, fx and FAT32.
 * player.c is compiled with SHUFFLE_RUST_CORE so the C WAV adapter stays. */
#include "shuffle/rust_core.h"
enum audio_hint audio_probe(const uint8_t *p,size_t n){return (enum audio_hint)shuffle_rs_probe(p,n);}
int lrc_line(const char *p,size_t n,lyric_visit visit,void *ctx){return shuffle_rs_lyrics(p,n,visit,ctx);}
int fx_init(struct shuffle_fx *s,enum fx_preset p){return shuffle_rs_fx_init(s,(uint32_t)p);}
void fx_reset(struct shuffle_fx *s){if(s)(void)shuffle_rs_fx_init(s,s->preset);}
int fx_process(struct shuffle_fx *s,const int16_t *in,int16_t *out,size_t frames,uint16_t ch,uint32_t rate){
    if(!s||!in||!out||(ch!=1&&ch!=2)||frames>128u/ch)return -1;
    /* Stage separately, so invalid input never changes the caller's output. */
    int16_t pcm[128];size_t n=frames*ch;
    for(size_t i=0;i<n;++i)pcm[i]=in[i];
    int r=shuffle_rs_fx_process(s,pcm,n,ch,rate);
    if(!r)for(size_t i=0;i<n;++i)out[i]=pcm[i];
    return r;
}
int fat32_mount(struct fat32 *f,fat_read_sector read,void *ctx,uint32_t base,uint32_t count){return shuffle_rs_fat_mount(f,read,ctx,base,count);}
int fat_mount_native(struct fat32 *f,fat_read_native read,void *ctx,uint32_t base,uint32_t count,uint16_t bps){return shuffle_rs_fat_mount_native(f,read,ctx,base,count,bps);}
int fat32_find(struct fat32 *f,const char name[11],struct fat_file *out){return shuffle_rs_fat_find(f,name,out);}
int fat32_read(void *ctx,uint32_t offset,uint8_t *out,size_t n){return shuffle_rs_fat_read(ctx,offset,out,n);}
int fat32_walk(struct fat32 *f,fat_visit visit,void *ctx){return shuffle_rs_fat_walk(f,visit,ctx);}
