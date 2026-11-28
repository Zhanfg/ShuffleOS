#include "shuffle/audio_probe.h"
#include <assert.h>
#include <stdio.h>
#define CHECK(s,h) assert(audio_probe((const uint8_t *)(s),sizeof(s)-1)==(h))
int main(void)
{
    CHECK("fLaC", AUDIO_FLAC);
    CHECK("OggS", AUDIO_OGG);
    CHECK("RIFFxxxxWAVE", AUDIO_WAVE);
    CHECK("FORMxxxxAIFF", AUDIO_AIFF);
    CHECK("FORMxxxxAIFC", AUDIO_AIFF);
    CHECK("xxxxftyp", AUDIO_ISOBMFF);
    CHECK("ID3xxxxxxx", AUDIO_ID3);
    CHECK("\xff\xfb", AUDIO_MPEG_OR_ADTS);
    CHECK("RIFFxxxxAVI ", AUDIO_UNKNOWN);
    CHECK("RIFF", AUDIO_UNKNOWN);
    CHECK("fLa", AUDIO_UNKNOWN);
    CHECK("ID3", AUDIO_UNKNOWN);
    CHECK("", AUDIO_UNKNOWN);
    assert(audio_probe(NULL, 100)==AUDIO_UNKNOWN);
    uint8_t sample[16] = {0};
    for (size_t n = 0; n <= sizeof sample; ++n)
        assert(audio_probe(sample,n)==AUDIO_UNKNOWN);
    puts("audio probe: 31 checks passed");
    return 0;
}
