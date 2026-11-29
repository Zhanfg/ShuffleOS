#ifndef SHUFFLE_DECODER_H
#define SHUFFLE_DECODER_H
#include <stddef.h>
#include <stdint.h>
/* Return 0 for PCM or EOF (frames=0), negative for error.
 * Samples are interleaved PCM16; capacity is in samples, not frames. */
typedef int (*decoder_pull)(void *,int16_t *,size_t,size_t *,uint16_t *,uint32_t *);
#endif
