#include "algorithms/lzw.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace compress::algorithms {

namespace {

constexpr std::uint32_t kMagic = 0x31575a4cu;  // LZW1
constexpr std::uint16_t kClearCode = 256;
constexpr std::uint16_t kEndCode = 257;
constexpr std::uint16_t kFirstFreeCode = 258;

template <typename T>
void append_le(std::vector<std::uint8_t>& out, T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(value) >> (8u * i)) & 0xffu));
    }
}

template <typename T>
bool read_le(const std::vector<std::uint8_t>& in, std::size_t& offset, T& value) {
    if (offset + sizeof(T) > in.size()) {
        return false;
    }
    std::uint64_t acc = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        acc |= (static_cast<std::uint64_t>(in[offset + i]) << (8u * i));
    }
    value = static_cast<T>(acc);
    offset += sizeof(T);
    return true;
}

}  // namespace

std::vector<std::uint8_t> lzw_compress(const std::vector<std::uint8_t>& input, const int compression_level) {
    const std::uint32_t max_entries = static_cast<std::uint32_t>(std::clamp(1u << (10u + compression_level / 2u), 1024u, 65535u));

    std::unordered_map<std::string, std::uint16_t> dict;
    dict.reserve(static_cast<std::size_t>(max_entries));

    const auto reset_dict = [&dict]() {
        dict.clear();
        for (int i = 0; i < 256; ++i) {
            dict.emplace(std::string(1, static_cast<char>(i)), static_cast<std::uint16_t>(i));
        }
    };

    reset_dict();
    std::uint16_t next_code = kFirstFreeCode;

    std::vector<std::uint16_t> codes;
    codes.reserve(input.size() / 2 + 16);
    codes.push_back(kClearCode);

    std::string w;
    w.reserve(32);

    for (const std::uint8_t byte : input) {
        const char c = static_cast<char>(byte);
        std::string wc = w;
        wc.push_back(c);

        const auto it = dict.find(wc);
        if (it != dict.end()) {
            w = std::move(wc);
            continue;
        }

        if (!w.empty()) {
            codes.push_back(dict.at(w));
        }

        if (next_code < max_entries) {
            dict.emplace(std::move(wc), next_code++);
        } else {
            codes.push_back(kClearCode);
            reset_dict();
            next_code = kFirstFreeCode;
        }

        w.assign(1, c);
    }

    if (!w.empty()) {
        codes.push_back(dict.at(w));
    }

    codes.push_back(kEndCode);

    std::vector<std::uint8_t> out;
    out.reserve(codes.size() * sizeof(std::uint16_t) + 24);
    append_le(out, kMagic);
    append_le(out, static_cast<std::uint32_t>(input.size()));
    append_le(out, max_entries);
    append_le(out, static_cast<std::uint32_t>(codes.size()));
    for (const auto code : codes) {
        append_le(out, code);
    }
    return out;
}

std::vector<std::uint8_t> lzw_decompress(const std::vector<std::uint8_t>& input) {
    std::size_t offset = 0;

    std::uint32_t magic = 0;
    std::uint32_t original_size = 0;
    std::uint32_t max_entries = 0;
    std::uint32_t code_count = 0;

    if (!read_le(input, offset, magic) || magic != kMagic || !read_le(input, offset, original_size) ||
        !read_le(input, offset, max_entries) || !read_le(input, offset, code_count)) {
        throw std::runtime_error("Invalid LZW header");
    }

    if (max_entries < 1024 || max_entries > 65535) {
        throw std::runtime_error("Invalid LZW dictionary size");
    }

    if (offset + static_cast<std::size_t>(code_count) * sizeof(std::uint16_t) > input.size()) {
        throw std::runtime_error("Truncated LZW codes");
    }

    std::vector<std::uint16_t> codes;
    codes.reserve(code_count);
    for (std::uint32_t i = 0; i < code_count; ++i) {
        std::uint16_t code = 0;
        if (!read_le(input, offset, code)) {
            throw std::runtime_error("Corrupt LZW code table");
        }
        codes.push_back(code);
    }

    std::vector<std::string> dict(static_cast<std::size_t>(max_entries));

    const auto reset_dict = [&dict]() {
        for (auto& e : dict) {
            e.clear();
        }
        for (int i = 0; i < 256; ++i) {
            dict[static_cast<std::size_t>(i)] = std::string(1, static_cast<char>(i));
        }
    };

    reset_dict();
    std::uint16_t next_code = kFirstFreeCode;

    std::vector<std::uint8_t> out;
    out.reserve(original_size);

    std::string prev;

    for (const std::uint16_t code : codes) {
        if (code == kClearCode) {
            reset_dict();
            next_code = kFirstFreeCode;
            prev.clear();
            continue;
        }

        if (code == kEndCode) {
            break;
        }

        std::string entry;
        if (code < next_code && !dict[static_cast<std::size_t>(code)].empty()) {
            entry = dict[static_cast<std::size_t>(code)];
        } else if (code == next_code && !prev.empty()) {
            entry = prev;
            entry.push_back(prev.front());
        } else {
            throw std::runtime_error("Corrupt LZW code stream");
        }

        out.insert(out.end(), entry.begin(), entry.end());

        if (!prev.empty() && next_code < max_entries) {
            std::string new_entry = prev;
            new_entry.push_back(entry.front());
            dict[static_cast<std::size_t>(next_code++)] = std::move(new_entry);
        }

        prev = std::move(entry);
    }

    if (out.size() != original_size) {
        throw std::runtime_error("LZW output size mismatch");
    }

    return out;
}

}  // namespace compress::algorithms
