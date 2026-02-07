#include "core/bitstream.h"

#include <stdexcept>

namespace compress::core {

void BitWriter::write_bit(const bool bit) {
    current_byte_ <<= 1u;
    current_byte_ |= static_cast<std::uint8_t>(bit ? 1u : 0u);
    ++bits_used_;
    if (bits_used_ == 8) {
        output_.push_back(current_byte_);
        current_byte_ = 0;
        bits_used_ = 0;
    }
}

void BitWriter::write_bits(const std::uint64_t value, const int num_bits) {
    if (num_bits < 0 || num_bits > 64) {
        throw std::invalid_argument("write_bits: invalid bit count");
    }
    int remaining = num_bits;
    while (remaining > 0) {
        const int space = 8 - bits_used_;
        if (remaining >= space) {
            // Fill the current byte completely
            current_byte_ <<= space;
            current_byte_ |= static_cast<std::uint8_t>((value >> (remaining - space)) & ((1u << space) - 1u));
            output_.push_back(current_byte_);
            current_byte_ = 0;
            bits_used_ = 0;
            remaining -= space;
        } else {
            // Partial fill
            current_byte_ <<= remaining;
            current_byte_ |= static_cast<std::uint8_t>(value & ((1u << remaining) - 1u));
            bits_used_ += remaining;
            remaining = 0;
        }
    }
}

void BitWriter::write_byte(const std::uint8_t byte) {
    align_to_byte();
    output_.push_back(byte);
}

void BitWriter::align_to_byte() {
    if (bits_used_ == 0) {
        return;
    }
    current_byte_ <<= (8 - bits_used_);
    output_.push_back(current_byte_);
    current_byte_ = 0;
    bits_used_ = 0;
}

std::vector<std::uint8_t> BitWriter::take() {
    align_to_byte();
    return std::move(output_);
}

const std::vector<std::uint8_t>& BitWriter::bytes() const noexcept { return output_; }

BitReader::BitReader(const std::vector<std::uint8_t>& input) : input_(input) {}

std::optional<bool> BitReader::read_bit() {
    if (byte_index_ >= input_.size()) {
        return std::nullopt;
    }
    const bool bit = ((input_[byte_index_] >> (7 - bit_index_)) & 1u) != 0;
    ++bit_index_;
    if (bit_index_ == 8) {
        bit_index_ = 0;
        ++byte_index_;
    }
    return bit;
}

std::optional<std::uint64_t> BitReader::read_bits(const int num_bits) {
    if (num_bits < 0 || num_bits > 64) {
        return std::nullopt;
    }

    // Check if enough bits remain
    const std::size_t total_bits = input_.size() * 8;
    const std::size_t current_pos = byte_index_ * 8 + static_cast<std::size_t>(bit_index_);
    if (current_pos + static_cast<std::size_t>(num_bits) > total_bits) {
        return std::nullopt;
    }

    std::uint64_t result = 0;
    int remaining = num_bits;

    while (remaining > 0) {
        const int avail = 8 - bit_index_;
        if (remaining >= avail) {
            // Take all remaining bits from current byte
            result <<= avail;
            result |= static_cast<std::uint64_t>(input_[byte_index_]) & ((1u << avail) - 1u);
            remaining -= avail;
            bit_index_ = 0;
            ++byte_index_;
        } else {
            // Take partial bits from current byte
            result <<= remaining;
            result |= static_cast<std::uint64_t>((input_[byte_index_] >> (avail - remaining)) & ((1u << remaining) - 1u));
            bit_index_ += remaining;
            remaining = 0;
        }
    }

    return result;
}

std::optional<std::uint8_t> BitReader::read_byte() {
    align_to_byte();
    if (byte_index_ >= input_.size()) {
        return std::nullopt;
    }
    return input_[byte_index_++];
}

void BitReader::align_to_byte() {
    if (bit_index_ == 0) {
        return;
    }
    bit_index_ = 0;
    ++byte_index_;
}

bool BitReader::eof() const noexcept { return byte_index_ >= input_.size(); }

std::size_t BitReader::bit_offset() const noexcept { return (byte_index_ * 8u) + static_cast<std::size_t>(bit_index_); }

}  // namespace compress::core
