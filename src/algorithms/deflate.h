#pragma once

#include <cstdint>
#include <vector>

#include "compress/compress.h"

namespace compress::algorithms {

std::vector<std::uint8_t> deflate_compress(const std::vector<std::uint8_t>& input, const Options& opts);
std::vector<std::uint8_t> deflate_decompress(const std::vector<std::uint8_t>& input);

}  // namespace compress::algorithms
