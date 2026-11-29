#ifndef SHUFFLE_VOICE_H
#define SHUFFLE_VOICE_H
#include "shuffle/fat32.h"
/* Match root /Voice/<music basename including extension>.opus.
 * Return 0 found, 1 missing, negative malformed/ambiguous. */
int voice_find(struct fat32 *,const char *,struct fat_file *);
#endif
