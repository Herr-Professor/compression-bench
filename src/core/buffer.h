#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <stdexcept>
#include <utility>
#include <vector>

namespace compress::core {

class CircularBuffer {
public:
    explicit CircularBuffer(std::size_t capacity);

    void push(std::uint8_t byte);
    std::uint8_t at_distance(std::size_t distance) const;
    std::size_t size() const noexcept;
    std::size_t capacity() const noexcept;

private:
    std::vector<std::uint8_t> data_;
    std::size_t head_ = 0;
    std::size_t size_ = 0;
};

template <typename T>
class MemoryPool {
public:
    explicit MemoryPool(std::size_t /*reserve*/ = 0) {}

    template <typename... Args>
    T* create(Args&&... args) {
        storage_.emplace_back(std::forward<Args>(args)...);
        return &storage_.back();
    }

    void clear() noexcept { storage_.clear(); }

private:
    std::deque<T> storage_;
};

}  // namespace compress::core
