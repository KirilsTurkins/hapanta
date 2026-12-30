#pragma once
#include <hapanta/detail/calling.h>

#include <cstdint>

namespace hap {
struct BytePartition {
    // The first and last legal 64-byte starts can be identical. Masks
    // are interleaved by 64-byte block, then by selector, low lane first.
    using Scan = void (HAPANTA_CALL *)(const uint8_t* first, const uint8_t* last, uint64_t* masks,
                          const uint8_t* selectors);
    // The single-selector kernel returns the union of input sign
    // bits. A zero result proves the entire span is ASCII.
    using Split = uint32_t (HAPANTA_CALL *)(const uint8_t* first, const uint8_t* last, uint64_t* masks,
                               const uint8_t* delimiter);
    struct Text {
        Split scan;
        uint8_t delimiter;
    };
    // A one-byte replacement writes to a separate, equally long span.
    // The last full block can overlap an earlier block. RCX and RDX
    // are the first and last legal input starts for both kernels.
    using Rewrite = void (HAPANTA_CALL *)(const char* first, const char* last, char* output, const uint8_t* operands);
    static constexpr unsigned maximum = 4, chunk = 64;
    enum Offset : unsigned { count, typed, selectors };
};
} // namespace hap
