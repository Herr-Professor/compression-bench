#include "algorithms/deflate.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <future>
#include <queue>
#include <stdexcept>
#include <vector>

#include "algorithms/lz77.h"
#include "core/bitstream.h"

namespace compress::algorithms {

namespace {

constexpr std::uint32_t kMagic = 0x31544644u;  // DFT1
constexpr int kMinMatchLen = 3;
constexpr int kMaxMatchLen = 258;
constexpr std::size_t kAlphabetSize = 513;
constexpr std::uint16_t kEndSymbol = 512;

struct Code {
    std::uint32_t bits = 0;
    std::uint8_t length = 0;
};

struct DecodeNode {
    int symbol = -1;
    int next[2] = {-1, -1};
};

struct EncodedBlock {
    std::uint8_t type = 0;  // 0 stored, 1 fixed, 2 dynamic
    std::uint32_t original_size = 0;
    std::vector<std::uint8_t> code_lengths;
    std::vector<std::uint8_t> payload;
};

struct TreeNode {
    int symbol = -1;
    std::uint32_t frequency = 0;
    int left = -1;
    int right = -1;
};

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

std::vector<std::uint8_t> build_fixed_lengths() {
    std::vector<std::uint8_t> lengths(kAlphabetSize, 0);
    for (int s = 0; s < 256; ++s) {
        lengths[static_cast<std::size_t>(s)] = 9;
    }
    for (int s = 256; s <= 511; ++s) {
        lengths[static_cast<std::size_t>(s)] = 10;
    }
    lengths[static_cast<std::size_t>(kEndSymbol)] = 10;
    return lengths;
}

std::vector<std::uint8_t> build_dynamic_lengths(const std::array<std::uint32_t, kAlphabetSize>& frequencies) {
    struct QueueEntry {
        std::uint32_t frequency;
        int node;
        bool operator>(const QueueEntry& other) const noexcept { return frequency > other.frequency; }
    };

    std::vector<TreeNode> nodes;
    nodes.reserve(kAlphabetSize * 2);

    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<>> pq;

    for (std::size_t i = 0; i < frequencies.size(); ++i) {
        if (frequencies[i] == 0) {
            continue;
        }
        nodes.push_back(TreeNode{static_cast<int>(i), frequencies[i], -1, -1});
        pq.push({frequencies[i], static_cast<int>(nodes.size() - 1)});
    }

    std::vector<std::uint8_t> lengths(kAlphabetSize, 0);

    if (pq.empty()) {
        lengths[0] = 1;
        return lengths;
    }

    if (pq.size() == 1) {
        lengths[static_cast<std::size_t>(nodes[static_cast<std::size_t>(pq.top().node)].symbol)] = 1;
        return lengths;
    }

    while (pq.size() > 1) {
        const QueueEntry a = pq.top();
        pq.pop();
        const QueueEntry b = pq.top();
        pq.pop();

        nodes.push_back(TreeNode{-1, a.frequency + b.frequency, a.node, b.node});
        pq.push({nodes.back().frequency, static_cast<int>(nodes.size() - 1)});
    }

    const int root = pq.top().node;

    std::vector<std::pair<int, int>> stack;
    stack.emplace_back(root, 0);

    while (!stack.empty()) {
        auto [node, depth] = stack.back();
        stack.pop_back();

        const TreeNode& n = nodes[static_cast<std::size_t>(node)];
        if (n.symbol >= 0) {
            lengths[static_cast<std::size_t>(n.symbol)] = static_cast<std::uint8_t>(std::max(1, depth));
            continue;
        }

        if (n.left >= 0) {
            stack.emplace_back(n.left, depth + 1);
        }
        if (n.right >= 0) {
            stack.emplace_back(n.right, depth + 1);
        }
    }

    for (auto& l : lengths) {
        l = static_cast<std::uint8_t>(std::min<int>(l, 24));
    }

    return lengths;
}

std::vector<Code> build_canonical_codes(const std::vector<std::uint8_t>& lengths) {
    std::size_t max_len = 0;
    for (const auto l : lengths) {
        max_len = std::max(max_len, static_cast<std::size_t>(l));
    }

    std::vector<std::uint32_t> bl_count(max_len + 1, 0);
    for (const auto l : lengths) {
        if (l > 0) {
            ++bl_count[static_cast<std::size_t>(l)];
        }
    }

    std::vector<std::uint32_t> next_code(max_len + 1, 0);
    std::uint32_t code = 0;
    for (std::size_t bits = 1; bits <= max_len; ++bits) {
        code = (code + bl_count[bits - 1]) << 1u;
        next_code[bits] = code;
    }

    std::vector<Code> codes(lengths.size());
    for (std::size_t symbol = 0; symbol < lengths.size(); ++symbol) {
        const auto len = lengths[symbol];
        if (len == 0) {
            continue;
        }
        codes[symbol].bits = next_code[static_cast<std::size_t>(len)]++;
        codes[symbol].length = len;
    }

    return codes;
}

std::vector<DecodeNode> build_decode_tree(const std::vector<Code>& codes) {
    std::vector<DecodeNode> nodes;
    nodes.push_back(DecodeNode{});

    for (std::size_t symbol = 0; symbol < codes.size(); ++symbol) {
        const Code c = codes[symbol];
        if (c.length == 0) {
            continue;
        }

        int cur = 0;
        for (int i = static_cast<int>(c.length) - 1; i >= 0; --i) {
            const int bit = static_cast<int>((c.bits >> i) & 1u);
            if (nodes[static_cast<std::size_t>(cur)].next[bit] == -1) {
                nodes[static_cast<std::size_t>(cur)].next[bit] = static_cast<int>(nodes.size());
                nodes.push_back(DecodeNode{});
            }
            cur = nodes[static_cast<std::size_t>(cur)].next[bit];
        }
        nodes[static_cast<std::size_t>(cur)].symbol = static_cast<int>(symbol);
    }

    return nodes;
}

int decode_symbol(core::BitReader& reader, const std::vector<DecodeNode>& tree) {
    int cur = 0;
    while (true) {
        if (cur < 0 || static_cast<std::size_t>(cur) >= tree.size()) {
            throw std::runtime_error("Corrupt decode tree traversal");
        }
        const DecodeNode& n = tree[static_cast<std::size_t>(cur)];
        if (n.symbol >= 0) {
            return n.symbol;
        }

        const auto bit = reader.read_bit();
        if (!bit.has_value()) {
            throw std::runtime_error("Unexpected EOF while decoding symbol");
        }
        cur = n.next[bit.value() ? 1 : 0];
    }
}

std::vector<std::uint8_t> encode_tokens(const std::vector<LZ77Token>& tokens, const std::vector<std::uint8_t>& lengths) {
    const std::vector<Code> codes = build_canonical_codes(lengths);

    core::BitWriter writer;

    for (const auto& token : tokens) {
        if (!token.is_match) {
            const Code c = codes[token.literal];
            writer.write_bits(c.bits, c.length);
            continue;
        }

        const std::size_t symbol = 256u + static_cast<std::size_t>(token.length - kMinMatchLen);
        if (symbol >= static_cast<std::size_t>(kEndSymbol)) {
            throw std::runtime_error("LZ77 length exceeds DEFLATE symbol range");
        }
        const Code c = codes[symbol];
        writer.write_bits(c.bits, c.length);
        writer.write_bits(token.offset, 16);
    }

    const Code end = codes[static_cast<std::size_t>(kEndSymbol)];
    writer.write_bits(end.bits, end.length);
    return writer.take();
}

std::array<std::uint32_t, kAlphabetSize> count_symbols(const std::vector<LZ77Token>& tokens) {
    std::array<std::uint32_t, kAlphabetSize> freq{};

    for (const auto& token : tokens) {
        if (!token.is_match) {
            ++freq[token.literal];
        } else {
            const std::size_t symbol = 256u + static_cast<std::size_t>(token.length - kMinMatchLen);
            if (symbol < static_cast<std::size_t>(kEndSymbol)) {
                ++freq[symbol];
            }
        }
    }

    ++freq[static_cast<std::size_t>(kEndSymbol)];
    return freq;
}

std::vector<std::uint8_t> decode_payload(const std::vector<std::uint8_t>& payload,
                                         const std::vector<std::uint8_t>& lengths,
                                         const std::size_t expected_size) {
    const auto codes = build_canonical_codes(lengths);
    const auto tree = build_decode_tree(codes);

    core::BitReader reader(payload);

    std::vector<std::uint8_t> out;
    out.reserve(expected_size);

    while (true) {
        const int symbol = decode_symbol(reader, tree);

        if (symbol < 256) {
            out.push_back(static_cast<std::uint8_t>(symbol));
        } else if (symbol == static_cast<int>(kEndSymbol)) {
            break;
        } else {
            const std::size_t length = static_cast<std::size_t>(symbol - 256 + kMinMatchLen);
            const auto offset_bits = reader.read_bits(16);
            if (!offset_bits.has_value()) {
                throw std::runtime_error("Unexpected EOF while reading DEFLATE offset");
            }

            const std::size_t offset = static_cast<std::size_t>(offset_bits.value());
            if (offset == 0 || offset > out.size()) {
                throw std::runtime_error("Invalid DEFLATE offset");
            }

            for (std::size_t i = 0; i < length; ++i) {
                out.push_back(out[out.size() - offset]);
            }
        }

        if (out.size() > expected_size) {
            throw std::runtime_error("DEFLATE block overflow");
        }
    }

    if (out.size() != expected_size) {
        throw std::runtime_error("DEFLATE block size mismatch");
    }

    return out;
}

EncodedBlock encode_block(const std::vector<std::uint8_t>& block, const Options& opts) {
    if (block.empty()) {
        return EncodedBlock{0, 0, {}, {}};
    }

    const LZ77Options lz_opts{std::clamp(opts.window_size, 4096, 32768), std::clamp(opts.lookahead_size, 16, 258),
                              std::clamp(opts.compression_level, 1, 9), true};

    std::vector<LZ77Token> tokens = lz77_tokenize(block, lz_opts);

    for (auto& token : tokens) {
        if (token.is_match) {
            token.length = static_cast<std::uint16_t>(std::clamp<int>(token.length, kMinMatchLen, kMaxMatchLen));
        }
    }

    const auto dynamic_freq = count_symbols(tokens);
    const auto fixed_lengths = build_fixed_lengths();
    const auto dynamic_lengths = build_dynamic_lengths(dynamic_freq);

    // Estimate encoded sizes in bits to avoid encoding tokens twice.
    std::size_t match_offset_bits = 0;
    for (const auto& token : tokens) {
        if (token.is_match) {
            match_offset_bits += 16;
        }
    }

    auto estimate_bits = [&](const std::vector<std::uint8_t>& lengths) -> std::size_t {
        std::size_t bits = 0;
        for (std::size_t i = 0; i < kAlphabetSize; ++i) {
            bits += static_cast<std::size_t>(lengths[i]) * static_cast<std::size_t>(dynamic_freq[i]);
        }
        return bits + match_offset_bits;
    };

    const std::size_t stored_size = block.size();
    const std::size_t fixed_est = (estimate_bits(fixed_lengths) + 7u) / 8u;
    const std::size_t dynamic_est = (estimate_bits(dynamic_lengths) + 7u) / 8u + dynamic_lengths.size();

    EncodedBlock best;
    best.original_size = static_cast<std::uint32_t>(block.size());

    if (stored_size <= fixed_est && stored_size <= dynamic_est) {
        best.type = 0;
        best.payload = block;
    } else if (fixed_est <= dynamic_est || opts.compression_level <= 4) {
        best.type = 1;
        best.payload = encode_tokens(tokens, fixed_lengths);
    } else {
        best.type = 2;
        best.code_lengths = dynamic_lengths;
        best.payload = encode_tokens(tokens, dynamic_lengths);
    }

    return best;
}

}  // namespace

std::vector<std::uint8_t> deflate_compress(const std::vector<std::uint8_t>& input, const Options& opts) {
    const std::size_t block_size = 64u * 1024u;
    const std::size_t block_count = input.empty() ? 0u : ((input.size() + block_size - 1u) / block_size);

    std::vector<EncodedBlock> blocks(block_count);

    if (opts.threads > 1 && block_count > 1) {
        std::vector<std::future<EncodedBlock>> futures;
        futures.reserve(block_count);

        for (std::size_t i = 0; i < block_count; ++i) {
            const std::size_t begin = i * block_size;
            const std::size_t end = std::min(input.size(), begin + block_size);
            std::vector<std::uint8_t> chunk(input.begin() + static_cast<std::ptrdiff_t>(begin),
                                            input.begin() + static_cast<std::ptrdiff_t>(end));
            futures.emplace_back(std::async(std::launch::async, [chunk = std::move(chunk), opts]() mutable {
                return encode_block(chunk, opts);
            }));
        }

        for (std::size_t i = 0; i < block_count; ++i) {
            blocks[i] = futures[i].get();
        }
    } else {
        for (std::size_t i = 0; i < block_count; ++i) {
            const std::size_t begin = i * block_size;
            const std::size_t end = std::min(input.size(), begin + block_size);
            std::vector<std::uint8_t> chunk(input.begin() + static_cast<std::ptrdiff_t>(begin),
                                            input.begin() + static_cast<std::ptrdiff_t>(end));
            blocks[i] = encode_block(chunk, opts);
        }
    }

    std::vector<std::uint8_t> out;
    out.reserve(input.size() / 2 + 1024);

    append_le(out, kMagic);
    append_le(out, static_cast<std::uint32_t>(input.size()));
    append_le(out, static_cast<std::uint32_t>(block_size));
    append_le(out, static_cast<std::uint16_t>(std::clamp(opts.window_size, 4096, 32768)));
    append_le(out, static_cast<std::uint16_t>(std::clamp(opts.lookahead_size, 16, 258)));
    append_le(out, static_cast<std::uint32_t>(blocks.size()));

    for (const auto& b : blocks) {
        out.push_back(b.type);
        append_le(out, b.original_size);

        if (b.type == 2) {
            for (const auto len : b.code_lengths) {
                out.push_back(len);
            }
        }

        append_le(out, static_cast<std::uint32_t>(b.payload.size()));
        out.insert(out.end(), b.payload.begin(), b.payload.end());
    }

    return out;
}

std::vector<std::uint8_t> deflate_decompress(const std::vector<std::uint8_t>& input) {
    std::size_t offset = 0;

    std::uint32_t magic = 0;
    std::uint32_t original_size = 0;
    std::uint32_t block_size = 0;
    std::uint16_t window_size = 0;
    std::uint16_t lookahead_size = 0;
    std::uint32_t block_count = 0;

    if (!read_le(input, offset, magic) || magic != kMagic || !read_le(input, offset, original_size) ||
        !read_le(input, offset, block_size) || !read_le(input, offset, window_size) ||
        !read_le(input, offset, lookahead_size) || !read_le(input, offset, block_count)) {
        throw std::runtime_error("Invalid DEFLATE header");
    }

    (void)window_size;
    (void)lookahead_size;

    std::vector<std::uint8_t> out;
    out.reserve(original_size);

    for (std::uint32_t b = 0; b < block_count; ++b) {
        if (offset >= input.size()) {
            throw std::runtime_error("Truncated DEFLATE block header");
        }

        const std::uint8_t type = input[offset++];
        std::uint32_t original_block_size = 0;
        if (!read_le(input, offset, original_block_size)) {
            throw std::runtime_error("Invalid DEFLATE block size");
        }

        std::vector<std::uint8_t> lengths;
        if (type == 2) {
            if (offset + kAlphabetSize > input.size()) {
                throw std::runtime_error("Invalid DEFLATE dynamic lengths");
            }
            lengths.assign(input.begin() + static_cast<std::ptrdiff_t>(offset),
                           input.begin() + static_cast<std::ptrdiff_t>(offset + kAlphabetSize));
            offset += kAlphabetSize;
        } else if (type == 1) {
            lengths = build_fixed_lengths();
        }

        std::uint32_t payload_size = 0;
        if (!read_le(input, offset, payload_size) || offset + payload_size > input.size()) {
            throw std::runtime_error("Invalid DEFLATE block payload");
        }

        std::vector<std::uint8_t> payload(input.begin() + static_cast<std::ptrdiff_t>(offset),
                                          input.begin() + static_cast<std::ptrdiff_t>(offset + payload_size));
        offset += payload_size;

        if (type == 0) {
            if (payload.size() != original_block_size) {
                throw std::runtime_error("Stored block size mismatch");
            }
            out.insert(out.end(), payload.begin(), payload.end());
        } else if (type == 1 || type == 2) {
            const std::vector<std::uint8_t> block = decode_payload(payload, lengths, original_block_size);
            out.insert(out.end(), block.begin(), block.end());
        } else {
            throw std::runtime_error("Unknown DEFLATE block type");
        }
    }

    if (block_size != 0 && out.size() != original_size) {
        throw std::runtime_error("DEFLATE output size mismatch");
    }

    return out;
}

}  // namespace compress::algorithms
