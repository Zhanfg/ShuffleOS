#include "preview.h"
#include <vector>
#include <cstdio>
int main(int argc,char **argv){
    if(argc!=2)return 2;
    std::vector<int16_t> a(48000*2*3),b(a.size());
    size_t n=0,m=0;
    if(shuffle_preview(argv[1],0,a.data(),a.size(),&n)||shuffle_preview(argv[1],2,b.data(),b.size(),&m)||n!=m||n==0||a==b)return 1;
    bool stereo=false;for(size_t i=0;i<n;i+=2)if(a[i]!=a[i+1]){stereo=true;break;}
    if(!stereo)return 1;
    printf("Native PCM preview: %zu samples, stereo retained, FX changes PCM\n",n);return 0;
}
