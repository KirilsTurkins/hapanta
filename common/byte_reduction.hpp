#pragma once
#include <hapanta/detail/calling.h>

#include <cstdint>

namespace hap {
// A span kernel receives a scalar threshold, the first accessible byte
// and the number of bytes. A search returns the length on a miss.
struct ByteReduction {
    enum class Mode { count, first_true, first_false, positions };
    static constexpr unsigned lanes = 32;
    static constexpr unsigned minimum = lanes;
    // Scalar and packed byte queries use this input limit. It also
    // bounds the greatest zero-based index seen by range consumers.
    static constexpr uint32_t input_limit = 65536;
    // The positions entry receives [out, limit) and the last safe vector
    // start. Return the next free slot or null on scratch exhaustion.
    using Positions = uint32_t* (HAPANTA_CALL *)(const uint8_t*, const uint8_t*, uint32_t*, uint32_t*, const uint8_t*);
    using Kernel = uint64_t (HAPANTA_CALL *)(const uint8_t*, const uint8_t*, uint64_t);
};
} // namespace hap
