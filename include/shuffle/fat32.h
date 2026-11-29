#ifndef SHUFFLE_FAT32_H
#define SHUFFLE_FAT32_H
#include "shuffle/wav.h"
/* Read exactly one 512-byte sector. Volume starts at caller-supplied LBA. */
typedef int (*fat_read_sector)(void *,uint32_t,uint8_t *);
typedef int (*fat_read_native)(void *,uint32_t,uint8_t *,size_t);
/* Source-compatible extension: rebuild all C callers with this header.
 * Original C implementation is still FAT32/512 only. */
struct fat32 {fat_read_sector read;void *ctx;uint32_t base,total,fat,data,clusters,root;uint8_t spc;
    fat_read_native native_read;uint16_t bps;uint8_t kind;uint32_t root_sectors;};
struct fat_file {struct fat32 *fs;uint32_t first,size;};
int fat32_mount(struct fat32 *,fat_read_sector,void *,uint32_t,uint32_t);
#ifdef SHUFFLE_RUST_CORE
/* Rust-backed FAT16/FAT32, native 512/4096-byte sectors. */
int fat_mount_native(struct fat32 *,fat_read_native,void *,uint32_t,uint32_t,uint16_t);
#endif
/* Root-only 8.3 filename, canonical padded 11-byte uppercase representation. */
int fat32_find(struct fat32 *,const char name[11],struct fat_file *);
int fat32_read(void *,uint32_t,uint8_t *,size_t);
typedef int (*fat_visit)(void *,const char *,const struct fat_file *);
int fat32_walk(struct fat32 *,fat_visit,void *);
#endif
