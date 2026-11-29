#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Decode up to 30 seconds to caller-owned interleaved PCM16, 48 kHz stereo.
 * Presets correspond to firmware FX_PURE..FX_SPATIAL. No external codec. */
int shuffle_preview(const char *source,int preset,int16_t *pcm,size_t capacity,size_t *samples);
#ifdef __cplusplus
}
#endif
