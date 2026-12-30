#pragma once

#include "common/handle.hpp"
#include <iterator>

namespace hap::rt {
// Reflection and constant comparisons share one spelling for every kind.
inline constexpr const char* kind_names[] = {
    "·",   "ℤ",           "ℚ",    "i8",      "i16",  "i32",   "i64",     "u8",   "u16",
    "u32", "u64",         "f32",  "f64",     "flag", "text",  "char",    "unit", "record",
    "box", "alternative", "verb", "request", "view", "range", "resource"};
static_assert(std::size(kind_names) == static_cast<unsigned>(Kind::opaque) + 1);
} // namespace hap::rt
