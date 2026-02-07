#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace compress::algorithms {

struct LZ77Options {
    int window_size = 32768;
    int lookahead_size = 258;
    int compression_level = 6;
    bool lazy_matching = true;
};

struct LZ77Token {
    bool is_match = false;
    std::uint16_t offset = 0;
    std::uint16_t length = 0;
    std::uint8_t literal = 0;
};

std::vector<LZ77Token> lz77_tokenize(const std::vector<std::uint8_t>& input, const LZ77Options& opts);
std::vector<std::uint8_t> lz77_detokenize(const std::vector<LZ77Token>& tokens, std::size_t expected_size);
std::vector<std::uint8_t> lz77_compress(const std::vector<std::uint8_t>& input, const LZ77Options& opts);
std::vector<std::uint8_t> lz77_decompress(const std::vector<std::uint8_t>& input);

}  // namespace compress::algorithms
