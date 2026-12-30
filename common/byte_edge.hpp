#pragma once

#include "common/byte_query.hpp"

// A position query over a byte comparison can start at either end.
// The selection pass has normalized the test to "input OP threshold".
// Source order is only needed by the checked comparison on fallback.
namespace hap {
struct ByteEdge {
    BytePredicate test;
    bool reverse;
    bool unwrapped;

    static ByteEdge make(ByteQuery source, bool truth, bool reverse, bool unwrapped) {
        using P = BytePredicate;
        static constexpr P negate[] = {P::ne, P::equal, P::ge, P::gt, P::le, P::lt};
        auto test = source.test;
        if (!truth)
            test = negate[static_cast<unsigned>(test)];
        return {test, reverse, unwrapped};
    }
    uint64_t encode() const {
        return uint64_t(test) | (uint64_t(reverse) << 8) | (uint64_t(unwrapped) << 9);
    }
    static ByteEdge read(uint64_t bits) {
        return {BytePredicate(bits & 255), bool(bits & 256), bool(bits & 512)};
    }
};
} // namespace hap
