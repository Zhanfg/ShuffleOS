#include "shuffle/rust_core.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* C reference is compiled under distinct symbols. */
int c_fx_init(struct shuffle_fx *,enum fx_preset);
void c_fx_reset(struct shuffle_fx *);
int c_fx_process(struct shuffle_fx *,const int16_t *,int16_t *,size_t,uint16_t,uint32_t);
int main(void){
    assert(shuffle_rs_state_size()==sizeof(struct shuffle_rs_state));
    assert(shuffle_rs_fx_size()==sizeof(struct shuffle_fx));
    assert(shuffle_rs_fat_size()==sizeof(struct fat32));
    struct shuffle_fx c,r;
    int16_t in[128],a[128],b[128];
    unsigned seed=123;
    unsigned long samples=0;
    for(unsigned p=0;p<=4;++p)for(unsigned ch=1;ch<=2;++ch)for(unsigned k=0;k<2;++k){
        unsigned rate=k?48000:44100;
        assert(!c_fx_init(&c,(enum fx_preset)p)&&!fx_init(&r,(enum fx_preset)p));
        for(unsigned j=0;j<256;++j){
            for(unsigned i=0;i<128;++i){seed=1664525u*seed+1013904223u;in[i]=(int16_t)(seed>>16);}
            assert(!c_fx_process(&c,in,a,128/ch,(uint16_t)ch,rate));
            assert(!fx_process(&r,in,b,128/ch,(uint16_t)ch,rate));
            assert(!memcmp(a,b,sizeof a));samples+=128;
        }
    }
    printf("Rust/C ABI sizes and FX exact parity: %lu PCM samples\n",samples);return 0;
}
