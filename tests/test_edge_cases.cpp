#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "compress/compress.h"

int main() {
    const std::vector<std::uint8_t> empty;
    const std::vector<std::uint8_t> single{42};
    const std::vector<std::uint8_t> repeated(4096, 7);

    for (const auto algo : {compress::Algorithm::Huffman, compress::Algorithm::LZ77, compress::Algorithm::DEFLATE,
                            compress::Algorithm::RLE, compress::Algorithm::LZW}) {
        compress::Options opts;
        opts.algo = algo;
        opts.compression_level = 9;

        auto encoded = compress::compress(empty, opts);
        auto decoded = compress::decompress(encoded, algo);
        assert(decoded == empty);

        encoded = compress::compress(single, opts);
        decoded = compress::decompress(encoded, algo);
        assert(decoded == single);

        encoded = compress::compress(repeated, opts);
        decoded = compress::decompress(encoded, algo);
        assert(decoded == repeated);
    }

    std::cout << "test_edge_cases passed\n";
    return 0;
}
