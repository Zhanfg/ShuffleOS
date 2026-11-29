#include "shuffle/lyrics.h"
static int digit(char c){return c>='0'&&c<='9';}
static int time_tag(const char *p,size_t n,size_t *used,uint32_t *ms){
    if(n<7||p[0]!='['||!digit(p[1]))return 0;
    size_t i=1;uint32_t min=0;
    for(;i<n&&digit(p[i]);++i){if(min>9999)return -1;min=min*10+(unsigned)(p[i]-'0');}
    if(i>=n||p[i++]!=':')return 0;
    if(n-i<3||!digit(p[i])||!digit(p[i+1]))return -1;
    uint32_t sec=(unsigned)(p[i]-'0')*10+(unsigned)(p[i+1]-'0');i+=2;
    if(sec>=60)return -1;
    uint32_t frac=0,scale=100;
    if(i<n&&p[i]=='.'){
        ++i;if(i>=n||!digit(p[i]))return -1;
        unsigned count=0;
        while(i<n&&digit(p[i])){
            if(++count>3)return -1;
            frac+=(unsigned)(p[i++]-'0')*scale;scale/=10;
        }
    }
    if(i>=n||p[i]!=']')return -1;
    uint64_t value=(uint64_t)min*60000+sec*1000+frac;
    if(value>UINT32_MAX)return -1;
    *used=i+1;*ms=(uint32_t)value;return 1;
}
int lrc_line(const char *p,size_t n,lyric_visit visit,void *ctx){
    if(!p||!visit||n>4096)return -1;
    if(n>=3&&(uint8_t)p[0]==0xef&&(uint8_t)p[1]==0xbb&&(uint8_t)p[2]==0xbf){p+=3;n-=3;}
    while(n&&(p[n-1]=='\n'||p[n-1]=='\r'))--n;
    uint32_t times[32];unsigned count=0;size_t at=0;
    while(at<n){
        size_t used=0;uint32_t ms=0;int r=time_tag(p+at,n-at,&used,&ms);
        if(r<0)return -1;
        if(!r)break;
        if(count==32)return -1;
        times[count++]=ms;at+=used;
    }
    for(unsigned i=0;i<count;++i){int r=visit(ctx,times[i],p+at,n-at);if(r)return r;}
    return 0;
}
