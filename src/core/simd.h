#pragma once

#include <cstddef>
#include <cstdint>

namespace compress::core {

std::size_t match_length_simd(const std::uint8_t* a, const std::uint8_t* b, std::size_t max_len) noexcept;

}  // namespace compress::core
