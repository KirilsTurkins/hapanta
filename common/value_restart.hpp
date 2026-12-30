#pragma once

#include "common/value_word.hpp"
#include <cstddef>

namespace hap::rt::transient {
// Private result convention at a loop back edge. Zero declines, yes
// keeps the existing operands and a pointer supplies their new words.
struct TailArguments {
    Word left, right;
};
static_assert(offsetof(TailArguments, left) == 0 && offsetof(TailArguments, right) == sizeof(Word));
inline constexpr unsigned minimum_batch = 8192, maximum_batch = 32768;

const TailArguments* compact_tail(Space&, Word left, Word right, size_t mark);
} // namespace hap::rt::transient
