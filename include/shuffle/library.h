#ifndef SHUFFLE_LIBRARY_H
#define SHUFFLE_LIBRARY_H
#include "shuffle/fat32.h"
#include "shuffle/audio_probe.h"
enum music_format { MUSIC_UNKNOWN,MUSIC_WAV,MUSIC_MP3,MUSIC_FLAC,MUSIC_AIFF,MUSIC_OPUS,MUSIC_AAC,MUSIC_ALAC_OR_AAC,MUSIC_VORBIS,MUSIC_WMA,MUSIC_APE };
/* The path and file are borrowed for the duration of the callback. Copy to persist. */
typedef int (*music_visit)(void *,const char *,enum music_format,const struct fat_file *);
enum music_format music_classify(const char *,const uint8_t *,size_t);
int music_scan(struct fat32 *,music_visit,void *,uint32_t *);
#endif
