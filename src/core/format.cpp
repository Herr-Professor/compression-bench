#include "core/format.h"

#include <cstring>

#include "core/crc32.h"

namespace compress::core {

namespace {

template <typename T>
void append_le(std::vector<std::uint8_t>& out, T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(value) >> (i * 8u)) & 0xffu));
    }
}

template <typename T>
bool read_le(const std::vector<std::uint8_t>& data, std::size_t& offset, T& value) {
    if (offset + sizeof(T) > data.size()) {
        return false;
    }
    std::uint64_t acc = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        acc |= (static_cast<std::uint64_t>(data[offset + i]) << (i * 8u));
    }
    value = static_cast<T>(acc);
    offset += sizeof(T);
    return true;
}

}  // namespace

std::vector<std::uint8_t> pack_container(const std::vector<std::uint8_t>& original,
                                         const std::vector<std::uint8_t>& compressed,
                                         const Algorithm algo,
                                         const Options& opts) {
    FileHeader header;
    header.algorithm = static_cast<std::uint8_t>(algo);
    header.window_size = static_cast<std::uint32_t>(opts.window_size);
    header.compression_level = static_cast<std::uint32_t>(opts.compression_level);
    header.original_size = static_cast<std::uint64_t>(original.size());
    header.crc = crc32(original);
    header.payload_size = static_cast<std::uint64_t>(compressed.size());

    std::vector<std::uint8_t> out;
    out.reserve(sizeof(FileHeader) + compressed.size());

    append_le(out, header.magic);
    append_le(out, header.version);
    append_le(out, header.algorithm);
    append_le(out, header.flags);
    append_le(out, header.window_size);
    append_le(out, header.compression_level);
    append_le(out, header.original_size);
    append_le(out, header.crc);
    append_le(out, header.payload_size);

    out.insert(out.end(), compressed.begin(), compressed.end());
    return out;
}

bool unpack_container(const std::vector<std::uint8_t>& data, FileHeader& header, std::vector<std::uint8_t>& payload) {
    std::size_t offset = 0;
    if (!read_le(data, offset, header.magic) || !read_le(data, offset, header.version) ||
        !read_le(data, offset, header.algorithm) || !read_le(data, offset, header.flags) ||
        !read_le(data, offset, header.window_size) || !read_le(data, offset, header.compression_level) ||
        !read_le(data, offset, header.original_size) || !read_le(data, offset, header.crc) ||
        !read_le(data, offset, header.payload_size)) {
        return false;
    }

    if (header.magic != 0x31504d43u || header.version != 1) {
        return false;
    }

    if (header.algorithm > static_cast<std::uint8_t>(Algorithm::LZW)) {
        return false;
    }

    if (header.payload_size > data.size() || offset + header.payload_size > data.size()) {
        return false;
    }

    payload.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                   data.begin() + static_cast<std::ptrdiff_t>(offset + header.payload_size));
    return true;
}

}  // namespace compress::core
