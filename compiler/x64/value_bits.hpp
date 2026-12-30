#pragma once

#include "ir/byte_set.hpp"

namespace hap::x64::value_code {
enum class ByteLogic { none, intersect, unite, toggle };
constexpr ByteLogic byte_logic(std::string_view op) {
    return op == "hp_local_band"   ? ByteLogic::intersect
           : op == "hp_local_bor"  ? ByteLogic::unite
           : op == "hp_local_bxor" ? ByteLogic::toggle
                                   : ByteLogic::none;
}

// Any composition of bitwise operations with one constant operand
// maps x to (x & keep) ^ flip. Walk from the consumer back toward x.
// Bits already discarded by an outer operation cannot change flip.
struct ByteTransform {
    uint8_t keep = 255, flip = 0;
    constexpr void prepend(ByteLogic op, uint8_t argument) {
        switch (op) {
        case ByteLogic::intersect:
            keep &= argument;
            break;
        case ByteLogic::unite:
            flip ^= keep & argument;
            keep &= static_cast<uint8_t>(~argument);
            break;
        case ByteLogic::toggle:
            flip ^= keep & argument;
            break;
        case ByteLogic::none:
            break;
        }
    }
    ir::ByteSet preimage(const ir::ByteSet& set) const {
        ir::ByteSet result;
        for (unsigned x = 0; x < result.size(); ++x)
            result[x] = set[(x & keep) ^ flip];
        return result;
    }
};
} // namespace hap::x64::value_code
