#include "algorithms/lz77.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "core/bitstream.h"
#include "core/hash.h"
#include "core/simd.h"

namespace compress::algorithms {

namespace {

constexpr std::uint32_t kMagic = 0x37375a4cu;  // LZ77
constexpr int kMinMatch = 3;
constexpr std::size_t kHashSize = 1u << 15u;

struct Match {
    std::uint16_t offset = 0;
    std::uint16_t length = 0;
};

template <typename T>
void append_le(std::vector<std::uint8_t>& out, T value) {
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(value) >> (i * 8u)) & 0xffu));
    }
}

template <typename T>
bool read_le(const std::vector<std::uint8_t>& in, std::size_t& offset, T& value) {
    if (offset + sizeof(T) > in.size()) {
        return false;
    }
    std::uint64_t acc = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        acc |= (static_cast<std::uint64_t>(in[offset + i]) << (i * 8u));
    }
    value = static_cast<T>(acc);
    offset += sizeof(T);
    return true;
}

bool has_triplet(const std::size_t pos, const std::size_t n) { return pos + 2 < n; }

std::uint32_t hash_at(const std::vector<std::uint8_t>& input, const std::size_t pos) {
    return compress::core::hash_bytes_3(input[pos], input[pos + 1], input[pos + 2]) & (kHashSize - 1u);
}

Match find_best_match(const std::vector<std::uint8_t>& input,
                      const std::size_t pos,
                      const LZ77Options& opts,
                      const compress::core::HashChain& chain) {
    Match best;

    if (!has_triplet(pos, input.size())) {
        return best;
    }

    const std::size_t max_len = std::min<std::size_t>(static_cast<std::size_t>(opts.lookahead_size), input.size() - pos);
    const std::uint32_t key = hash_at(input, pos);

    int candidates = 0;
    const int max_candidates = 32 + std::max(1, opts.compression_level) * 16;
    for (std::int32_t c = chain.head(key); c >= 0 && candidates < max_candidates; c = chain.prev(static_cast<std::size_t>(c))) {
        ++candidates;

        const std::size_t candidate = static_cast<std::size_t>(c);
        if (candidate >= pos) {
            continue;
        }

        const std::size_t distance = pos - candidate;
        if (distance == 0 || distance > static_cast<std::size_t>(opts.window_size) ||
            distance > static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max())) {
            continue;
        }

        if (input[candidate] != input[pos]) {
            continue;
        }

        const std::size_t len = compress::core::match_length_simd(input.data() + candidate, input.data() + pos, max_len);
        if (len >= kMinMatch && len > best.length) {
            best.length = static_cast<std::uint16_t>(len);
            best.offset = static_cast<std::uint16_t>(distance);
            if (len == max_len) {
                break;
            }
        }
    }

    return best;
}

}  // namespace

std::vector<LZ77Token> lz77_tokenize(const std::vector<std::uint8_t>& input, const LZ77Options& opts) {
    LZ77Options cfg = opts;
    cfg.window_size = std::clamp(cfg.window_size, 4096, 32768);
    cfg.lookahead_size = std::clamp(cfg.lookahead_size, 16, 258);
    cfg.compression_level = std::clamp(cfg.compression_level, 1, 9);

    std::vector<LZ77Token> tokens;
    tokens.reserve(input.size() / 2 + 16);

    compress::core::HashChain chain(input.size(), kHashSize);

    std::size_t pos = 0;
    while (pos < input.size()) {
        const Match best = find_best_match(input, pos, cfg, chain);
        bool inserted_current = false;

        if (cfg.lazy_matching && best.length >= kMinMatch && has_triplet(pos + 1, input.size())) {
            if (has_triplet(pos, input.size())) {
                chain.insert(pos, hash_at(input, pos));
                inserted_current = true;
            }
            const Match next = find_best_match(input, pos + 1, cfg, chain);
            if (static_cast<unsigned>(next.length) > static_cast<unsigned>(best.length) + 1u) {
                tokens.push_back(LZ77Token{false, 0, 0, input[pos]});
                ++pos;
                continue;
            }
        }

        if (best.length >= kMinMatch) {
            tokens.push_back(LZ77Token{true, best.offset, best.length, 0});

            if (!inserted_current && has_triplet(pos, input.size())) {
                chain.insert(pos, hash_at(input, pos));
            }
            for (std::size_t i = 1; i < best.length && has_triplet(pos + i, input.size()); ++i) {
                chain.insert(pos + i, hash_at(input, pos + i));
            }

            pos += best.length;
        } else {
            tokens.push_back(LZ77Token{false, 0, 0, input[pos]});
            if (!inserted_current && has_triplet(pos, input.size())) {
                chain.insert(pos, hash_at(input, pos));
            }
            ++pos;
        }
    }

    return tokens;
}

std::vector<std::uint8_t> lz77_detokenize(const std::vector<LZ77Token>& tokens, const std::size_t expected_size) {
    std::vector<std::uint8_t> out;
    out.reserve(expected_size);

    for (const auto& token : tokens) {
        if (!token.is_match) {
            out.push_back(token.literal);
            continue;
        }

        if (token.offset == 0 || token.offset > out.size()) {
            throw std::runtime_error("Invalid LZ77 offset");
        }

        for (std::size_t i = 0; i < token.length; ++i) {
            out.push_back(out[out.size() - token.offset]);
        }
    }

    return out;
}

std::vector<std::uint8_t> lz77_compress(const std::vector<std::uint8_t>& input, const LZ77Options& opts) {
    const std::vector<LZ77Token> tokens = lz77_tokenize(input, opts);

    compress::core::BitWriter writer;
    for (const auto& token : tokens) {
        writer.write_bit(token.is_match);
        if (token.is_match) {
            writer.write_bits(token.offset, 16);
            writer.write_bits(token.length - 3u, 8);
        } else {
            writer.write_bits(token.literal, 8);
        }
    }
    std::vector<std::uint8_t> payload = writer.take();

    std::vector<std::uint8_t> out;
    out.reserve(payload.size() + 32);

    append_le(out, kMagic);
    append_le(out, static_cast<std::uint32_t>(input.size()));
    append_le(out, static_cast<std::uint16_t>(std::clamp(opts.window_size, 4096, 32768)));
    append_le(out, static_cast<std::uint16_t>(std::clamp(opts.lookahead_size, 16, 258)));
    append_le(out, static_cast<std::uint32_t>(tokens.size()));
    append_le(out, static_cast<std::uint32_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());

    return out;
}

std::vector<std::uint8_t> lz77_decompress(const std::vector<std::uint8_t>& input) {
    std::size_t offset = 0;

    std::uint32_t magic = 0;
    std::uint32_t original_size = 0;
    std::uint16_t window_size = 0;
    std::uint16_t lookahead = 0;
    std::uint32_t token_count = 0;
    std::uint32_t payload_size = 0;

    if (!read_le(input, offset, magic) || magic != kMagic || !read_le(input, offset, original_size) ||
        !read_le(input, offset, window_size) || !read_le(input, offset, lookahead) || !read_le(input, offset, token_count) ||
        !read_le(input, offset, payload_size)) {
        throw std::runtime_error("Invalid LZ77 header");
    }

    (void)window_size;
    (void)lookahead;

    if (offset + payload_size > input.size()) {
        throw std::runtime_error("Invalid LZ77 payload size");
    }

    std::vector<std::uint8_t> payload(input.begin() + static_cast<std::ptrdiff_t>(offset),
                                      input.begin() + static_cast<std::ptrdiff_t>(offset + payload_size));

    compress::core::BitReader reader(payload);
    std::vector<LZ77Token> tokens;
    tokens.reserve(token_count);

    for (std::uint32_t i = 0; i < token_count; ++i) {
        const auto is_match = reader.read_bit();
        if (!is_match.has_value()) {
            throw std::runtime_error("Unexpected EOF in LZ77 payload");
        }

        if (is_match.value()) {
            const auto off = reader.read_bits(16);
            const auto len = reader.read_bits(8);
            if (!off.has_value() || !len.has_value()) {
                throw std::runtime_error("Unexpected EOF in LZ77 match tuple");
            }
            tokens.push_back(
                LZ77Token{true, static_cast<std::uint16_t>(off.value()), static_cast<std::uint16_t>(len.value() + 3u), 0});
        } else {
            const auto lit = reader.read_bits(8);
            if (!lit.has_value()) {
                throw std::runtime_error("Unexpected EOF in LZ77 literal");
            }
            tokens.push_back(LZ77Token{false, 0, 0, static_cast<std::uint8_t>(lit.value())});
        }
    }

    std::vector<std::uint8_t> out = lz77_detokenize(tokens, original_size);
    if (out.size() != original_size) {
        throw std::runtime_error("LZ77 output size mismatch");
    }
    return out;
}

}  // namespace compress::algorithms
