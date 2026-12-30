#pragma once
#include <cstdint>

namespace hap {
// Properties of a complete, one-byte-in, one-byte-out map used by a
// text consumer. These bits travel alongside the expected kernel address.
struct ByteText {
    bool from_text, valid;

    constexpr uint64_t encode() const {
        return uint64_t(from_text) | (uint64_t(valid) << 1);
    }
    static constexpr ByteText read(uint64_t code) {
        return {bool(code & 1), bool(code & 2)};
    }
};
} // namespace hap
