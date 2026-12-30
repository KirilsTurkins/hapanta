#pragma once

#include <cstdint>

namespace hap {
// Patterns for which the front end can describe a single lexical call.
// Only unary and binary need no argument guards. A typed entry also has
// to agree with the live selector, including valence and form position.
enum class CallPattern : uint8_t {
    other,
    unary,
    binary,
    truth,
    form_left,
    form_right,
    integer,
    text,
    bytes,
    paired = 16
};

// The low two bits describe the right cell and the next two the left.
// A pair still fits in the binding's existing one-byte discriminator.
enum class ScalarCell : uint8_t { integer, byte, fixed, flag, unsupported };

constexpr CallPattern cell_pair(ScalarCell left, ScalarCell right) {
    if (left == ScalarCell::unsupported || right == ScalarCell::unsupported)
        return CallPattern::other;
    return static_cast<CallPattern>(static_cast<unsigned>(CallPattern::paired) |
                                    (static_cast<unsigned>(left) << 2) | static_cast<unsigned>(right));
}

constexpr bool paired_pattern(CallPattern pattern) {
    return (static_cast<unsigned>(pattern) & ~15u) == static_cast<unsigned>(CallPattern::paired);
}

constexpr ScalarCell cell_guard(CallPattern pattern, bool left) {
    return static_cast<ScalarCell>((static_cast<unsigned>(pattern) >> (left ? 2 : 0)) & 3);
}

constexpr bool guarded_pattern(CallPattern pattern) {
    return pattern == CallPattern::form_left || pattern == CallPattern::form_right ||
           pattern == CallPattern::integer || pattern == CallPattern::text || pattern == CallPattern::bytes ||
           paired_pattern(pattern);
}
} // namespace hap
