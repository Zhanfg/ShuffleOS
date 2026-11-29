#include "shuffle/fx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    struct shuffle_fx f;
    int16_t in[128],out[128],a[128],b[128];
    for(unsigned i=0;i<128;i++)in[i]=(int16_t)(i*499-32000);
    assert(!fx_init(&f,FX_PURE));assert(!fx_process(&f,in,out,64,2,192000));assert(!memcmp(in,out,sizeof in));
    for(int p=FX_ELECTRONIC;p<=FX_SPATIAL;p++){
        assert(!fx_init(&f,(enum fx_preset)p));
        struct shuffle_fx saved=f;
        assert(fx_process(&f,in,out,64,2,96000)<0);assert(!memcmp(&saved,&f,sizeof f));
        assert(!fx_process(&f,in,a,64,2,44100));fx_reset(&f);
        assert(!fx_process(&f,in,b,32,2,44100));assert(!fx_process(&f,in+64,b+64,32,2,44100));assert(!memcmp(a,b,sizeof a));
        assert(memcmp(in,a,sizeof a));
        for(unsigned j=0;j<1000;j++)assert(!fx_process(&f,in,out,64,2,48000));
        fx_reset(&f);memset(in,0,sizeof in);in[0]=30000;
        assert(!fx_process(&f,in,out,64,2,44100));
        if(p!=FX_SPATIAL)for(unsigned j=1;j<128;j+=2)assert(out[j]==0);
        for(unsigned j=0;j<128;j++)in[j]=(int16_t)(j*499-32000);
    }
    puts("FX: exact bypass, stereo independence, rate gate, block continuity, saturation PASS");return 0;
}
