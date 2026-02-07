#pragma once

#include <cstdint>
#include <vector>

#include "compress/compress.h"

namespace compress::core {

struct FileHeader {
    std::uint32_t magic = 0x31504d43u;  // CMP1
    std::uint8_t version = 1;
    std::uint8_t algorithm = 0;
    std::uint16_t flags = 0;
    std::uint32_t window_size = 0;
    std::uint32_t compression_level = 0;
    std::uint64_t original_size = 0;
    std::uint32_t crc = 0;
    std::uint64_t payload_size = 0;
};

std::vector<std::uint8_t> pack_container(const std::vector<std::uint8_t>& original,
                                         const std::vector<std::uint8_t>& compressed,
                                         Algorithm algo,
                                         const Options& opts);

bool unpack_container(const std::vector<std::uint8_t>& data,
                     FileHeader& header,
                     std::vector<std::uint8_t>& payload);

}  // namespace compress::core
