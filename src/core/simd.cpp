#include "core/simd.h"

#include <cstring>

#if defined(__AVX2__)
#include <immintrin.h>
#endif

namespace compress::core {

std::size_t match_length_simd(const std::uint8_t* a, const std::uint8_t* b, const std::size_t max_len) noexcept {
    std::size_t i = 0;

#if defined(__AVX2__)
    while (i + 32 <= max_len) {
        const __m256i va = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(a + i));
        const __m256i vb = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i));
        const __m256i cmp = _mm256_cmpeq_epi8(va, vb);
        const std::uint32_t mask = static_cast<std::uint32_t>(_mm256_movemask_epi8(cmp));
        if (mask != 0xffffffffu) {
            const std::uint32_t diff = ~mask;
            return i + static_cast<std::size_t>(__builtin_ctz(diff));
        }
        i += 32;
    }
#endif

    while (i < max_len && a[i] == b[i]) {
        ++i;
    }
    return i;
}

}  // namespace compress::core
