#pragma once

#include <cstdint>
#include <vector>

namespace compress::algorithms {

std::vector<std::uint8_t> lzw_compress(const std::vector<std::uint8_t>& input, int compression_level);
std::vector<std::uint8_t> lzw_decompress(const std::vector<std::uint8_t>& input);

}  // namespace compress::algorithms
