#pragma once

#include <cstdint>
#include <vector>

namespace compress::algorithms {

std::vector<std::uint8_t> rle_compress(const std::vector<std::uint8_t>& input);
std::vector<std::uint8_t> rle_decompress(const std::vector<std::uint8_t>& input);

}  // namespace compress::algorithms
