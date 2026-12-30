#pragma once

#include <cstdint>

namespace hap {
// The mapper captures three ordinary immutable vectors. The body and
// caller agree on the permutation of their one-based environment slots.
struct SparseLayout {
    uint32_t keys, edges, values;
    constexpr uint64_t encode() const {
        return keys | (uint64_t(edges) << 8) | (uint64_t(values) << 16);
    }
    static constexpr SparseLayout read(uint64_t bits) {
        return {uint8_t(bits), uint8_t(bits >> 8), uint8_t(bits >> 16)};
    }
    constexpr bool valid() const {
        return keys && keys <= 3 && edges && edges <= 3 && values && values <= 3 && keys != edges &&
               keys != values && edges != values;
    }
};
} // namespace hap
