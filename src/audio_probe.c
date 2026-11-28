#include "shuffle/audio_probe.h"

static int match(const uint8_t *p, size_t n, size_t off, const char *s, size_t len)
{
    if (off > n || len > n - off) return 0;
    for (size_t i = 0; i < len; ++i)
        if (p[off+i] != (uint8_t)s[i]) return 0;
    return 1;
}

enum audio_hint audio_probe(const uint8_t *data, size_t size)
{
    if (!data) return AUDIO_UNKNOWN;
    if (match(data,size,0,"fLaC",4)) return AUDIO_FLAC;
    if (match(data,size,0,"OggS",4)) return AUDIO_OGG;
    if (match(data,size,0,"RIFF",4) && match(data,size,8,"WAVE",4)) return AUDIO_WAVE;
    if (match(data,size,0,"FORM",4) &&
        (match(data,size,8,"AIFF",4) || match(data,size,8,"AIFC",4))) return AUDIO_AIFF;
    if (match(data,size,4,"ftyp",4)) return AUDIO_ISOBMFF;
    if (size >= 10 && match(data,size,0,"ID3",3)) return AUDIO_ID3;
    if (size >= 2 && data[0] == 0xff && (data[1] & 0xe0) == 0xe0) return AUDIO_MPEG_OR_ADTS;
    return AUDIO_UNKNOWN;
}
