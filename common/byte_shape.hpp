#pragma once
#include <hapanta/detail/calling.h>
#include <cstddef>
#include <cstdint>

namespace hap {
namespace rt {
using ByteKernel = std::size_t (HAPANTA_CALL *)(const uint8_t*, uint8_t*, std::size_t);
inline constexpr uint32_t predicate_limit = 16384;
} // namespace rt
// One machine word accompanies the code address across the object ABI.
// Element maps preserve every axis. Row maps replace the final extent.
enum class ByteMode : uint8_t { fields, value, predicate, digits, expansion, guarded };
struct ByteShape {
    ByteMode mode;
    unsigned input;
    unsigned output;
    unsigned bits;
    bool elementwise() const {
        return mode == ByteMode::value || mode == ByteMode::predicate;
    }
    uint64_t encode() const {
        return (uint64_t(mode) << 56) | (uint64_t(bits) << 48) | (uint64_t(input) << 32) | output;
    }
    static ByteShape read(uint64_t code) {
        return {ByteMode(code >> 56), unsigned((code >> 32) & 0xffff), unsigned(code),
                unsigned((code >> 48) & 255)};
    }
};
} // namespace hap
