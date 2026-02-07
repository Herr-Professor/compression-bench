#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace compress::algorithms {

struct HuffmanCode {
    std::uint64_t bits = 0;
    std::uint8_t length = 0;
};

std::vector<std::uint8_t> huffman_compress(const std::vector<std::uint8_t>& input);
std::vector<std::uint8_t> huffman_decompress(const std::vector<std::uint8_t>& input);

}  // namespace compress::algorithms
