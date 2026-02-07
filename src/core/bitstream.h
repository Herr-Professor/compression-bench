#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace compress::core {

class BitWriter {
public:
    void write_bit(bool bit);
    void write_bits(std::uint64_t value, int num_bits);
    void write_byte(std::uint8_t byte);
    void align_to_byte();
    std::vector<std::uint8_t> take();
    const std::vector<std::uint8_t>& bytes() const noexcept;

private:
    std::vector<std::uint8_t> output_;
    std::uint8_t current_byte_ = 0;
    int bits_used_ = 0;
};

class BitReader {
public:
    explicit BitReader(const std::vector<std::uint8_t>& input);

    std::optional<bool> read_bit();
    std::optional<std::uint64_t> read_bits(int num_bits);
    std::optional<std::uint8_t> read_byte();
    void align_to_byte();
    bool eof() const noexcept;
    std::size_t bit_offset() const noexcept;

private:
    const std::vector<std::uint8_t>& input_;
    std::size_t byte_index_ = 0;
    int bit_index_ = 0;
};

}  // namespace compress::core
