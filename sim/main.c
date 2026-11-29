#include "shuffle/player.h"
#include "player_fixture.h"
/* ARM semihosting is provided by QEMU only. */
static unsigned semihost(unsigned op, const void *arg) {
    register unsigned r0 __asm__("r0")=op;
    register const void *r1 __asm__("r1")=arg;
    __asm__ volatile("svc 0x123456" : "+r"(r0) : "r"(r1) : "memory","cc");
    return r0;
}
void *memcpy(void *dst,const void *src,size_t n) {
    unsigned char *d=dst; const unsigned char *s=src;
    for (size_t i=0;i<n;++i) d[i]=s[i];
    return dst;
}
void *memset(void *dst,int v,size_t n) {
    unsigned char *d=dst;
    for (size_t i=0;i<n;++i) d[i]=(unsigned char)v;
    return dst;
}
void sim_main(void) {
    unsigned status=(unsigned)playback_fixture_test();
    semihost(4,status?"SHUFFLE_SIM_FAIL\n":"SHUFFLE_SIM_PASS\n");
    unsigned args[2]={0x20026,status};
    semihost(0x20,args);
    for (;;) {}
}
