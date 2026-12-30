#pragma once

#include "common/value_word.hpp"

namespace hap::rt::transient {
// Bracket ordinals accept fixed integers. Counts and lengths in other
// operators keep their separate exact-integer requirements.
constexpr bool bracket_ordinal(Word raw, int64_t& n) {
    switch (raw & mask) {
    case index_tag:
        n = index_number(raw);
        return true;
    case byte_tag:
    case fixed_tag:
    case number_tag:
        n = number_value(raw);
        return true;
    default:
        return false;
    }
}
} // namespace hap::rt::transient
