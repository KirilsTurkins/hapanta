#pragma once

#include "common/byte_query.hpp"
#include <bitset>
#include <string_view>

namespace hap::ir {
using ByteSet = std::bitset<256>;

// The selection pass has already put the input on the left.
inline ByteSet byte_test(BytePredicate relation, uint8_t threshold) {
    ByteSet out;
    using P = BytePredicate;
    for (unsigned x = 0; x < 256; ++x) {
        switch (relation) {
        case P::equal:
            out[x] = x == threshold;
            break;
        case P::ne:
            out[x] = x != threshold;
            break;
        case P::lt:
            out[x] = x < threshold;
            break;
        case P::le:
            out[x] = x <= threshold;
            break;
        case P::gt:
            out[x] = x > threshold;
            break;
        case P::ge:
            out[x] = x >= threshold;
            break;
        }
    }
    return out;
}

inline ByteSet byte_members(std::string_view values) {
    ByteSet result;
    for (unsigned char c : values)
        result.set(c);
    return result;
}
} // namespace hap::ir
