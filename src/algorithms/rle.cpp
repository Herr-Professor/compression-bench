#include "algorithms/rle.h"

#include <stdexcept>

namespace compress::algorithms {

std::vector<std::uint8_t> rle_compress(const std::vector<std::uint8_t>& input) {
    std::vector<std::uint8_t> out;
    out.reserve(input.size() / 2 + 16);

    const auto emit_literals = [&out](const std::vector<std::uint8_t>& src, const std::size_t start, const std::size_t len) {
        std::size_t pos = start;
        std::size_t remaining = len;
        while (remaining > 0) {
            const std::size_t chunk = std::min<std::size_t>(remaining, 128);
            out.push_back(static_cast<std::uint8_t>((chunk - 1u) & 0x7fu));
            out.insert(out.end(), src.begin() + static_cast<std::ptrdiff_t>(pos),
                       src.begin() + static_cast<std::ptrdiff_t>(pos + chunk));
            pos += chunk;
            remaining -= chunk;
        }
    };

    std::size_t i = 0;
    std::size_t literal_start = 0;

    while (i < input.size()) {
        std::size_t run_len = 1;
        while (i + run_len < input.size() && input[i + run_len] == input[i] && run_len < 130) {
            ++run_len;
        }

        if (run_len >= 3) {
            if (i > literal_start) {
                emit_literals(input, literal_start, i - literal_start);
            }

            out.push_back(static_cast<std::uint8_t>(0x80u | ((run_len - 3u) & 0x7fu)));
            out.push_back(input[i]);
            i += run_len;
            literal_start = i;
        } else {
            ++i;
            if (i - literal_start == 128) {
                emit_literals(input, literal_start, 128);
                literal_start = i;
            }
        }
    }

    if (literal_start < input.size()) {
        emit_literals(input, literal_start, input.size() - literal_start);
    }

    return out;
}

std::vector<std::uint8_t> rle_decompress(const std::vector<std::uint8_t>& input) {
    std::vector<std::uint8_t> out;

    std::size_t i = 0;
    while (i < input.size()) {
        const std::uint8_t control = input[i++];
        if ((control & 0x80u) != 0) {
            const std::size_t len = static_cast<std::size_t>(control & 0x7fu) + 3u;
            if (i >= input.size()) {
                throw std::runtime_error("RLE stream truncated (run byte missing)");
            }
            const std::uint8_t value = input[i++];
            out.insert(out.end(), len, value);
        } else {
            const std::size_t len = static_cast<std::size_t>(control & 0x7fu) + 1u;
            if (i + len > input.size()) {
                throw std::runtime_error("RLE stream truncated (literal span)");
            }
            out.insert(out.end(), input.begin() + static_cast<std::ptrdiff_t>(i),
                       input.begin() + static_cast<std::ptrdiff_t>(i + len));
            i += len;
        }
    }

    return out;
}

}  // namespace compress::algorithms
