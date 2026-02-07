#pragma once

#include <cstddef>

namespace compress::utils {

std::size_t peak_rss_bytes();
std::size_t current_rss_bytes();

}  // namespace compress::utils
