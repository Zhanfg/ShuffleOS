#ifndef SHUFFLE_AUDIO_PROBE_H
#define SHUFFLE_AUDIO_PROBE_H
#include <stddef.h>
#include <stdint.h>
/* Container hints only; not validation or proof of decoder availability. */
enum audio_hint { AUDIO_UNKNOWN, AUDIO_FLAC, AUDIO_OGG, AUDIO_WAVE, AUDIO_AIFF, AUDIO_ISOBMFF, AUDIO_ID3, AUDIO_MPEG_OR_ADTS };
enum audio_hint audio_probe(const uint8_t *data, size_t size);
#endif
