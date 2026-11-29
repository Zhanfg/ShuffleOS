#pragma once
#include <filesystem>
#include <cstdint>
struct TransferStats{uint64_t bytes;double seconds;};
TransferStats verified_copy(const std::filesystem::path &,const std::filesystem::path &);
