#include <cassert>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

#include "compress/compress.h"

int main() {
    std::mt19937 rng(1337);
    std::uniform_int_distribution<int> dist(0, 255);

    std::vector<std::uint8_t> random_data(1 << 15);
    for (auto& b : random_data) {
        b = static_cast<std::uint8_t>(dist(rng));
    }

    std::vector<std::uint8_t> patterned;
    patterned.reserve(1 << 15);
    for (int i = 0; i < (1 << 12); ++i) {
        patterned.push_back('A');
        patterned.push_back('B');
        patterned.push_back('C');
        patterned.push_back('D');
    }

    for (const auto& data : {random_data, patterned}) {
        for (const auto algo : {compress::Algorithm::Huffman, compress::Algorithm::LZ77, compress::Algorithm::DEFLATE,
                                compress::Algorithm::RLE, compress::Algorithm::LZW}) {
            compress::Options opts;
            opts.algo = algo;
            opts.compression_level = 7;
            opts.threads = 2;

            const auto encoded = compress::compress(data, opts);
            const auto decoded = compress::decompress(encoded, algo);
            assert(decoded == data);
        }
    }

    std::cout << "test_correctness passed\n";
    return 0;
}
