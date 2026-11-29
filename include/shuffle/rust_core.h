#ifndef SHUFFLE_RUST_CORE_H
#define SHUFFLE_RUST_CORE_H
#include "shuffle/player.h"
#include "shuffle/fat32.h"
#include "shuffle/fx.h"
#include "shuffle/lyrics.h"
#include "shuffle/audio_probe.h"
uint32_t shuffle_rs_step(struct shuffle_rs_state *,decoder_pull,void *,pcm_sink,void *);
size_t shuffle_rs_state_size(void);
uint32_t shuffle_rs_probe(const uint8_t *,size_t);
uint32_t shuffle_rs_classify(const char *,const uint8_t *,size_t);
int shuffle_rs_lyrics(const char *,size_t,lyric_visit,void *);
size_t shuffle_rs_fx_size(void);
int shuffle_rs_fx_init(struct shuffle_fx *,uint32_t);
int shuffle_rs_fx_process(struct shuffle_fx *,int16_t *,size_t,uint16_t,uint32_t);
size_t shuffle_rs_fat_size(void);
int shuffle_rs_fat_mount(struct fat32 *,fat_read_sector,void *,uint32_t,uint32_t);
int shuffle_rs_fat_mount_native(struct fat32 *,fat_read_native,void *,uint32_t,uint32_t,uint16_t);
int shuffle_rs_fat_find(struct fat32 *,const char *,struct fat_file *);
int shuffle_rs_fat_read(void *,uint32_t,uint8_t *,size_t);
int shuffle_rs_fat_walk(struct fat32 *,fat_visit,void *);
#endif
