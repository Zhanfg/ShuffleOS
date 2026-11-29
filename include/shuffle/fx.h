#ifndef SHUFFLE_FX_H
#define SHUFFLE_FX_H
#include <stdint.h>
#include <stddef.h>
enum fx_preset { FX_PURE, FX_ELECTRONIC, FX_BASS, FX_VOCAL, FX_SPATIAL };
struct fx_history { int32_t x1,x2,y1,y2; };
struct shuffle_fx {
    enum fx_preset preset;
    uint32_t rate;
    uint16_t channels;
    struct fx_history eq[2][10];
    int32_t cross[2];
};
int fx_init(struct shuffle_fx *,enum fx_preset);
void fx_reset(struct shuffle_fx *);
/* Pure is exact bypass; other presets support 44.1/48 kHz, mono/stereo.
 * Input/output may alias. State changes only on success. */
int fx_process(struct shuffle_fx *,const int16_t *,int16_t *,size_t,uint16_t,uint32_t);
#endif
