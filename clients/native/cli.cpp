#include "importer.h"
#include <cstdio>
#include <cstdlib>
int main(int argc,char **argv){
    if(argc!=5){std::fprintf(stderr,"usage: import-test source root bitrate allow-lossy\n");return 2;}
    char name[4096],msg[4096];
    int rc=shuffle_import(argv[1],argv[2],std::atoi(argv[3]),std::atoi(argv[4]),name,sizeof name,msg,sizeof msg);
    if(rc){std::fprintf(stderr,"%s\n",msg);return 1;}
    std::printf("%s: %s\n",name,msg);return 0;
}
