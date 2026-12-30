#pragma once

#include "common/value_word.hpp"

namespace hap::rt::transient {
// One immediate in the private entry ABI. Low bit selects the left
// argument as the counter. The high 61 bits hold a signed step.
struct Series {
    enum Kind : Word { drop_triangle = 0, add = 2, triangle = 4, drop = 6 };

    Word bits;
    static constexpr Word plan(Kind kind, bool left, int64_t step) {
        if ((kind == triangle || kind == drop_triangle) && step != 1 && step != -1)
            return 0;
        auto word = number_word(step);
        return word ? (word & ~mask) | kind | Word(left) : 0;
    }
    constexpr bool left() const {
        return bits & 1;
    }
    constexpr Kind kind() const {
        return static_cast<Kind>(bits & 6);
    }
    constexpr int64_t step() const {
        return number_value(bits);
    }
};
} // namespace hap::rt::transient
