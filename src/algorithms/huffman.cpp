#include "algorithms/huffman.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <vector>

#include "core/bitstream.h"
#include "core/buffer.h"

namespace compress::algorithms {

namespace {

struct Node {
    std::uint16_t symbol = 0;
    std::uint32_t frequency = 0;
    Node* left = nullptr;
    Node* right = nullptr;

    bool is_leaf() const noexcept { return left == nullptr && right == nullptr; }
};

struct QueueNode {
    Node* node;
    std::uint32_t frequency;

    bool operator>(const QueueNode& other) const noexcept { return frequency > other.frequency; }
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

Node* build_tree(const std::array<std::uint32_t, 256>& frequencies, core::MemoryPool<Node>& pool) {
    std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<>> pq;
    std::size_t symbols = 0;

    for (std::size_t i = 0; i < frequencies.size(); ++i) {
        if (frequencies[i] == 0) {
            continue;
        }
        ++symbols;
        Node* n = pool.create();
        n->symbol = static_cast<std::uint16_t>(i);
        n->frequency = frequencies[i];
        n->left = nullptr;
        n->right = nullptr;
        pq.push({n, n->frequency});
    }

    if (symbols == 0) {
        return nullptr;
    }

    if (symbols == 1) {
        return pq.top().node;
    }

    while (pq.size() > 1) {
        QueueNode a = pq.top();
        pq.pop();
        QueueNode b = pq.top();
        pq.pop();

        Node* parent = pool.create();
        parent->symbol = 0;
        parent->frequency = a.frequency + b.frequency;
        parent->left = a.node;
        parent->right = b.node;
        pq.push({parent, parent->frequency});
    }

    return pq.top().node;
}

void assign_codes(const Node* node,
                  const std::uint64_t bits,
                  const std::uint8_t length,
                  std::array<HuffmanCode, 256>& codes) {
    if (node == nullptr) {
        return;
    }
    if (node->is_leaf()) {
        if (length == 0) {
            codes[node->symbol] = HuffmanCode{0, 1};
        } else {
            codes[node->symbol] = HuffmanCode{bits, length};
        }
        return;
    }
    assign_codes(node->left, (bits << 1u), static_cast<std::uint8_t>(length + 1u), codes);
    assign_codes(node->right, (bits << 1u) | 1u, static_cast<std::uint8_t>(length + 1u), codes);
}

}  // namespace

std::vector<std::uint8_t> huffman_compress(const std::vector<std::uint8_t>& input) {
    std::array<std::uint32_t, 256> frequencies{};
    for (const std::uint8_t b : input) {
        ++frequencies[b];
    }

    std::size_t symbol_count = 0;
    for (const std::uint32_t f : frequencies) {
        if (f > 0) {
            ++symbol_count;
        }
    }

    core::MemoryPool<Node> pool(symbol_count == 0 ? 1 : symbol_count * 2 + 1);
    Node* root = build_tree(frequencies, pool);

    std::array<HuffmanCode, 256> codes{};
    if (root != nullptr) {
        assign_codes(root, 0, 0, codes);
    }

    std::vector<std::uint8_t> out;
    out.reserve(input.size() / 2 + 2048);

    append_le(out, static_cast<std::uint32_t>(0x31554648u));  // HFU1
    append_le(out, static_cast<std::uint64_t>(input.size()));
    append_le(out, static_cast<std::uint16_t>(symbol_count));

    for (std::size_t i = 0; i < frequencies.size(); ++i) {
        if (frequencies[i] == 0) {
            continue;
        }
        out.push_back(static_cast<std::uint8_t>(i));
        append_le(out, frequencies[i]);
    }

    core::BitWriter writer;
    for (const std::uint8_t b : input) {
        const auto code = codes[b];
        writer.write_bits(code.bits, code.length);
    }

    std::vector<std::uint8_t> payload = writer.take();
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

std::vector<std::uint8_t> huffman_decompress(const std::vector<std::uint8_t>& input) {
    std::size_t offset = 0;
    std::uint32_t magic = 0;
    std::uint64_t original_size = 0;
    std::uint16_t symbol_count = 0;

    if (!read_le(input, offset, magic) || magic != 0x31554648u || !read_le(input, offset, original_size) ||
        !read_le(input, offset, symbol_count)) {
        throw std::runtime_error("Invalid Huffman stream header");
    }

    std::array<std::uint32_t, 256> frequencies{};
    for (std::uint16_t i = 0; i < symbol_count; ++i) {
        if (offset >= input.size()) {
            throw std::runtime_error("Invalid Huffman table");
        }
        const std::uint8_t symbol = input[offset++];
        std::uint32_t freq = 0;
        if (!read_le(input, offset, freq)) {
            throw std::runtime_error("Invalid Huffman table frequency");
        }
        frequencies[symbol] = freq;
    }

    core::MemoryPool<Node> pool(symbol_count == 0 ? 1 : symbol_count * 2 + 1);
    Node* root = build_tree(frequencies, pool);

    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(original_size));

    if (original_size == 0) {
        return out;
    }

    if (root == nullptr) {
        throw std::runtime_error("Missing Huffman tree for non-empty output");
    }

    if (root->is_leaf()) {
        out.assign(static_cast<std::size_t>(original_size), static_cast<std::uint8_t>(root->symbol));
        return out;
    }

    std::vector<std::uint8_t> payload(input.begin() + static_cast<std::ptrdiff_t>(offset), input.end());
    core::BitReader reader(payload);

    const Node* cur = root;
    while (out.size() < original_size) {
        const auto bit = reader.read_bit();
        if (!bit.has_value()) {
            throw std::runtime_error("Unexpected EOF in Huffman payload");
        }
        cur = bit.value() ? cur->right : cur->left;
        if (cur == nullptr) {
            throw std::runtime_error("Corrupt Huffman bitstream");
        }
        if (cur->is_leaf()) {
            out.push_back(static_cast<std::uint8_t>(cur->symbol));
            cur = root;
        }
    }

    return out;
}

}  // namespace compress::algorithms
