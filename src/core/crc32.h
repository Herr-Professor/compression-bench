#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace compress::core {

std::uint32_t crc32(const std::uint8_t* data, std::size_t len);
std::uint32_t crc32(const std::vector<std::uint8_t>& data);

}  // namespace compress::core
