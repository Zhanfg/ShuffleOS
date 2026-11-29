#include "transfer.h"
#include <fstream>
#include <array>
#include <chrono>
#include <stdexcept>
#include <memory>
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
    // Exclusive copy semantics: never overwrite a file owned by another process.
    if(!fs::copy_file(src,dst))throw std::runtime_error("publish failed");
    double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    try{
        if(fs::file_size(dst)!=size||hash_file(src)!=hash_file(dst))throw std::runtime_error("SHA-256 verification failed");
    }catch(...){std::error_code ec;fs::remove(dst,ec);throw;}
    return {size,seconds};
}
