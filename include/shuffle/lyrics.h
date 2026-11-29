#ifndef SHUFFLE_LYRICS_H
#define SHUFFLE_LYRICS_H
#include <stddef.h>
#include <stdint.h>
/* The borrowed text is UTF-8 as provided by the caller. Multiple time tags
 * are emitted individually in input order; callback nonzero stops parsing. */
typedef int (*lyric_visit)(void *,uint32_t,const char *,size_t);
int lrc_line(const char *,size_t,lyric_visit,void *);
#endif
