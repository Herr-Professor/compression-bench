#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace compress::core {

constexpr std::uint32_t hash_bytes_3(std::uint8_t a, std::uint8_t b, std::uint8_t c) noexcept {
    constexpr std::uint32_t kMul = 2654435761u;
    const std::uint32_t value = (static_cast<std::uint32_t>(a) << 16u) |
                                (static_cast<std::uint32_t>(b) << 8u) |
                                static_cast<std::uint32_t>(c);
    return (value * kMul) >> 17u;
}

class HashChain {
public:
    HashChain(std::size_t input_size, std::size_t table_size);

    void reset();
    void insert(std::size_t pos, std::uint32_t key);

    std::int32_t head(std::uint32_t key) const;
    std::int32_t prev(std::size_t pos) const;

private:
    std::vector<std::int32_t> head_;
    std::vector<std::int32_t> prev_;
};

}  // namespace compress::core
