#include "compress/compress.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "algorithms/deflate.h"
#include "algorithms/huffman.h"
#include "algorithms/lz77.h"
#include "algorithms/lzw.h"
#include "algorithms/rle.h"

namespace compress {

std::vector<std::uint8_t> compress(const std::vector<std::uint8_t>& data, const Options& opts) {
    switch (opts.algo) {
        case Algorithm::Huffman:
            return algorithms::huffman_compress(data);
        case Algorithm::LZ77:
            return algorithms::lz77_compress(data, algorithms::LZ77Options{opts.window_size, opts.lookahead_size,
                                                                          opts.compression_level, true});
        case Algorithm::DEFLATE:
            return algorithms::deflate_compress(data, opts);
        case Algorithm::RLE:
            return algorithms::rle_compress(data);
        case Algorithm::LZW:
            return algorithms::lzw_compress(data, opts.compression_level);
        default:
            throw std::invalid_argument("Unknown algorithm");
    }
}

std::vector<std::uint8_t> decompress(const std::vector<std::uint8_t>& data, const Algorithm algo) {
    switch (algo) {
        case Algorithm::Huffman:
            return algorithms::huffman_decompress(data);
        case Algorithm::LZ77:
            return algorithms::lz77_decompress(data);
        case Algorithm::DEFLATE:
            return algorithms::deflate_decompress(data);
        case Algorithm::RLE:
            return algorithms::rle_decompress(data);
        case Algorithm::LZW:
            return algorithms::lzw_decompress(data);
        default:
            throw std::invalid_argument("Unknown algorithm");
    }
}

Compressor::Compressor(Options opts) : opts_(std::move(opts)) {}

void Compressor::write(const std::uint8_t* data, const std::size_t len) {
    if (data == nullptr || len == 0) {
        return;
    }
    buffer_.insert(buffer_.end(), data, data + static_cast<std::ptrdiff_t>(len));
    stats_.bytes_in += len;
}

std::vector<std::uint8_t> Compressor::finish() {
    auto out = compress(buffer_, opts_);
    stats_.bytes_out = out.size();
    return out;
}

const StreamStats& Compressor::stats() const noexcept { return stats_; }

Decompressor::Decompressor(const Algorithm algo) : algo_(algo) {}

void Decompressor::write(const std::uint8_t* data, const std::size_t len) {
    if (data == nullptr || len == 0) {
        return;
    }
    buffer_.insert(buffer_.end(), data, data + static_cast<std::ptrdiff_t>(len));
    stats_.bytes_in += len;
}

std::vector<std::uint8_t> Decompressor::read() {
    auto out = decompress(buffer_, algo_);
    stats_.bytes_out = out.size();
    return out;
}

const StreamStats& Decompressor::stats() const noexcept { return stats_; }

std::string to_string(const Algorithm algo) {
    switch (algo) {
        case Algorithm::Huffman:
            return "huffman";
        case Algorithm::LZ77:
            return "lz77";
        case Algorithm::DEFLATE:
            return "deflate";
        case Algorithm::RLE:
            return "rle";
        case Algorithm::LZW:
            return "lzw";
        default:
            return "unknown";
    }
}

Algorithm algorithm_from_string(const std::string& name) {
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (lower == "huffman") {
        return Algorithm::Huffman;
    }
    if (lower == "lz77") {
        return Algorithm::LZ77;
    }
    if (lower == "deflate") {
        return Algorithm::DEFLATE;
    }
    if (lower == "rle") {
        return Algorithm::RLE;
    }
    if (lower == "lzw") {
        return Algorithm::LZW;
    }

    throw std::invalid_argument("Unsupported algorithm: " + name);
}

}  // namespace compress
