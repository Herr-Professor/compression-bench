#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace compress {

enum class Algorithm : std::uint8_t {
    Huffman = 0,
    LZ77 = 1,
    DEFLATE = 2,
    RLE = 3,
    LZW = 4
};

struct Options {
    Algorithm algo = Algorithm::DEFLATE;
    int compression_level = 6;
    int window_size = 32768;
    int lookahead_size = 258;
    int threads = 1;
    bool verbose = false;
};

struct StreamStats {
    std::size_t bytes_in = 0;
    std::size_t bytes_out = 0;
};

std::vector<std::uint8_t> compress(const std::vector<std::uint8_t>& data, const Options& opts = {});
std::vector<std::uint8_t> decompress(const std::vector<std::uint8_t>& data, Algorithm algo);

class Compressor {
public:
    explicit Compressor(Options opts = {});

    void write(const std::uint8_t* data, std::size_t len);
    std::vector<std::uint8_t> finish();
    const StreamStats& stats() const noexcept;

private:
    Options opts_;
    std::vector<std::uint8_t> buffer_;
    StreamStats stats_{};
};

class Decompressor {
public:
    explicit Decompressor(Algorithm algo);

    void write(const std::uint8_t* data, std::size_t len);
    std::vector<std::uint8_t> read();
    const StreamStats& stats() const noexcept;

private:
    Algorithm algo_;
    std::vector<std::uint8_t> buffer_;
    StreamStats stats_{};
};

std::string to_string(Algorithm algo);
Algorithm algorithm_from_string(const std::string& name);

}  // namespace compress
