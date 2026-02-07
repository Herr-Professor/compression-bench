#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "algorithms/huffman.h"

int main() {
    const std::string text =
        "the quick brown fox jumps over the lazy dog. the quick brown fox jumps over the lazy dog.";
    std::vector<std::uint8_t> input(text.begin(), text.end());

    const auto compressed = compress::algorithms::huffman_compress(input);
    const auto restored = compress::algorithms::huffman_decompress(compressed);

    assert(restored == input);
    assert(!compressed.empty());

    std::vector<std::uint8_t> single(1024, 'A');
    const auto compressed_single = compress::algorithms::huffman_compress(single);
    const auto restored_single = compress::algorithms::huffman_decompress(compressed_single);
    assert(restored_single == single);

    std::cout << "test_huffman passed\n";
    return 0;
}
