#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace hap {
struct Number {
    std::string form;
    uint64_t bits = 0;
    std::string exact;
};
// The spelling has already been tokenized and decoded as UTF-8.
Number number(std::string spelling);
inline constexpr std::string_view builtin_forms[]{"ℤ", "ℚ", "flag", "text", "char", "unit", "i8", "i16",
                                                 "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"};
bool builtin_form(std::string_view name);
} // namespace hap
