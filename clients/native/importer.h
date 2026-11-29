#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Import one source into root/Music. bitrate=0 preserves original.
 * Other modes use embedded Opus VBR; existing lossy sources are preserved
 * unless allow_lossy is explicitly set. UTF-8 paths; no process spawning. */
int shuffle_import(const char *source,const char *root,int bitrate,int allow_lossy,
                   char *result,size_t capacity,char *error,size_t error_capacity);
#ifdef __cplusplus
}
#endif
