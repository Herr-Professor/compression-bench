#include "core/buffer.h"

namespace compress::core {

CircularBuffer::CircularBuffer(const std::size_t capacity) : data_(capacity, 0) {
    if (capacity == 0) {
        throw std::invalid_argument("CircularBuffer capacity must be > 0");
    }
}

void CircularBuffer::push(const std::uint8_t byte) {
    data_[head_] = byte;
    head_ = (head_ + 1) % data_.size();
    if (size_ < data_.size()) {
        ++size_;
    }
}

std::uint8_t CircularBuffer::at_distance(const std::size_t distance) const {
    if (distance == 0 || distance > size_) {
        throw std::out_of_range("distance out of range");
    }
    const std::size_t idx = (head_ + data_.size() - distance) % data_.size();
    return data_[idx];
}

std::size_t CircularBuffer::size() const noexcept { return size_; }
std::size_t CircularBuffer::capacity() const noexcept { return data_.size(); }

}  // namespace compress::core
