#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "algorithms/lz77.h"

int main() {
    std::string text;
    for (int i = 0; i < 200; ++i) {
        text += "ABABABABABABABABABAB_";
    }

    std::vector<std::uint8_t> input(text.begin(), text.end());

    compress::algorithms::LZ77Options opts;
    opts.window_size = 32768;
    opts.lookahead_size = 258;
    opts.compression_level = 8;
    opts.lazy_matching = true;

    const auto compressed = compress::algorithms::lz77_compress(input, opts);
    const auto restored = compress::algorithms::lz77_decompress(compressed);

    assert(restored == input);

    const auto tokens = compress::algorithms::lz77_tokenize(input, opts);
    bool has_match = false;
    for (const auto& t : tokens) {
        if (t.is_match) {
            has_match = true;
            break;
        }
    }
    assert(has_match);
    (void)has_match;

    std::cout << "test_lz77 passed\n";
    return 0;
}
