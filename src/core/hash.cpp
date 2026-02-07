#include "core/hash.h"

#include <algorithm>

namespace compress::core {

HashChain::HashChain(const std::size_t input_size, const std::size_t table_size)
    : head_(table_size, -1), prev_(input_size, -1) {}

void HashChain::reset() {
    std::fill(head_.begin(), head_.end(), -1);
    std::fill(prev_.begin(), prev_.end(), -1);
}

void HashChain::insert(const std::size_t pos, const std::uint32_t key) {
    if (pos >= prev_.size() || key >= head_.size()) {
        return;
    }
    prev_[pos] = head_[key];
    head_[key] = static_cast<std::int32_t>(pos);
}

std::int32_t HashChain::head(const std::uint32_t key) const {
    if (key >= head_.size()) {
        return -1;
    }
    return head_[key];
}

std::int32_t HashChain::prev(const std::size_t pos) const {
    if (pos >= prev_.size()) {
        return -1;
    }
    return prev_[pos];
}

}  // namespace compress::core
