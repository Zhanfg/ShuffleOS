#include "transfer.h"
#include <fstream>
#include <array>
#include <chrono>
#include <stdexcept>
#include <memory>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#endif
extern "C" {
#include <libavutil/sha.h>
#include <libavutil/mem.h>
}
namespace fs=std::filesystem;
using Hash=std::array<uint8_t,32>;
static Hash hash_file(const fs::path &p){
    std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("verification read failed");
    std::unique_ptr<AVSHA,decltype(&av_free)> sha(av_sha_alloc(),av_free);
    if(!sha||av_sha_init(sha.get(),256))throw std::runtime_error("hash initialization failed");
    std::array<char,65536> buf{};
    while(in){in.read(buf.data(),buf.size());if(in.gcount()>0)av_sha_update(sha.get(),reinterpret_cast<const uint8_t*>(buf.data()),size_t(in.gcount()));}
    if(!in.eof())throw std::runtime_error("verification read failed");
    Hash out{};av_sha_final(sha.get(),out.data());return out;
}
TransferStats verified_copy(const fs::path &src,const fs::path &dst){
    auto size=fs::file_size(src);
    if(fs::space(dst.parent_path()).available<size)throw std::runtime_error("insufficient destination space");
    auto start=std::chrono::steady_clock::now();
    std::ifstream in(src,std::ios::binary);
    if(!in)throw std::runtime_error("source read failed");
#ifdef _WIN32
    HANDLE fd=CreateFileW(dst.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(fd==INVALID_HANDLE_VALUE)throw std::runtime_error("destination already exists or cannot create");
#else
    int fd=open(dst.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);
    if(fd<0)throw std::runtime_error("destination already exists or cannot create");
#endif
    bool closed=false;
    try{
        std::array<char,65536> buf{};uint64_t written=0;
        while(in){
            in.read(buf.data(),buf.size());
            size_t n=size_t(in.gcount()),at=0;
            while(at<n){
#ifdef _WIN32
                DWORD count=0;
                if(!WriteFile(fd,buf.data()+at,DWORD(n-at),&count,nullptr)||!count)throw std::runtime_error("destination write failed");
#else
                ssize_t count=write(fd,buf.data()+at,n-at);
                if(count<0&&errno==EINTR)continue;
                if(count<=0)throw std::runtime_error("destination write failed");
#endif
                at+=size_t(count);written+=size_t(count);
            }
        }
        if(!in.eof()||written!=size)throw std::runtime_error("source read failed");
#ifdef _WIN32
        if(!FlushFileBuffers(fd))throw std::runtime_error("destination flush failed");
        BOOL close_result=CloseHandle(fd);closed=true;
        if(!close_result)throw std::runtime_error("destination close failed");
#else
        if(fsync(fd))throw std::runtime_error("destination flush failed");
        int close_result=close(fd);closed=true;
        if(close_result)throw std::runtime_error("destination close failed");
#endif
        double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        if(fs::file_size(dst)!=size||hash_file(src)!=hash_file(dst))throw std::runtime_error("SHA-256 verification failed");
        return {size,seconds};
    }catch(...){
        if(!closed){
#ifdef _WIN32
            CloseHandle(fd);
#else
            close(fd);
#endif
        }
        std::error_code ec;fs::remove(dst,ec);throw;
    }
}
