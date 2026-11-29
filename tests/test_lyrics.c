#include "shuffle/lyrics.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
struct state{unsigned count;uint32_t times[4];};
static int visit(void *ctx,uint32_t ms,const char *s,size_t n){
    struct state *a=ctx;assert(a->count<4&&n==5&&!memcmp(s,"hello",5));a->times[a->count++]=ms;return 0;
}
int main(void){
    struct state s={0};const char *line="[00:01.23][02:03.456]hello\r\n";
    assert(!lrc_line(line,strlen(line),visit,&s)&&s.count==2&&s.times[0]==1230&&s.times[1]==123456);
    line="[00:60.0]hello";assert(lrc_line(line,strlen(line),visit,&s)<0);
    line="[ar:artist]";assert(!lrc_line(line,strlen(line),visit,&s)&&s.count==2);
    line="[00:01]hello";assert(!lrc_line(line,strlen(line),visit,&s)&&s.times[2]==1000);
    puts("LRC multiple time tags and millisecond precision: PASS");return 0;
}
