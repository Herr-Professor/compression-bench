#include "core/crc32.h"

#include <array>

namespace compress::core {

namespace {

constexpr std::uint32_t kPolynomial = 0xedb88320u;

consteval auto generate_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int j = 0; j < 8; ++j) {
            c = (c & 1u) ? (kPolynomial ^ (c >> 1u)) : (c >> 1u);
        }
        table[i] = c;
    }
    return table;
}

constexpr auto kTable = generate_table();

}  // namespace

std::uint32_t crc32(const std::uint8_t* data, const std::size_t len) {
    std::uint32_t c = 0xffffffffu;
    for (std::size_t i = 0; i < len; ++i) {
        c = kTable[(c ^ data[i]) & 0xffu] ^ (c >> 8u);
    }
    return c ^ 0xffffffffu;
}

std::uint32_t crc32(const std::vector<std::uint8_t>& data) { return crc32(data.data(), data.size()); }

}  // namespace compress::core
