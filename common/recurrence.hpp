#pragma once

#include <cstdint>
#include <string_view>

namespace hap {
enum class Scalar : uint8_t { none, flag, i8, i16, i32, i64, u8, u16, u32, u64, f32, f64, label };
constexpr bool signed_scalar(Scalar t) {
    return t >= Scalar::i8 && t <= Scalar::i64;
}
constexpr bool integer_scalar(Scalar t) {
    return t >= Scalar::i8 && t <= Scalar::u64;
}
constexpr unsigned scalar_width(Scalar t) {
    return integer_scalar(t) ? 1u << ((unsigned(t) - unsigned(Scalar::i8)) % 4) : unsigned(t == Scalar::flag);
}
constexpr std::string_view scalar_name(Scalar t) {
    constexpr std::string_view names[]{"",    "flag", "i8",  "i16", "i32", "i64", "u8",
                                       "u16", "u32",  "u64", "f32", "f64", "text"};
    return t <= Scalar::label ? names[unsigned(t)] : names[0];
}
constexpr Scalar scalar_type(std::string_view name) {
    for (unsigned i = 1; i <= unsigned(Scalar::u64); ++i)
        if (scalar_name(Scalar(i)) == name)
            return Scalar(i);
    return Scalar::none;
}
// Floating values in a word map are opaque bit patterns. Keeping these
// separate from scalar_width excludes them from integer recurrences.
constexpr bool float_word(Scalar t) {
    return t == Scalar::f32 || t == Scalar::f64;
}
constexpr unsigned word_width(Scalar t) {
    return t == Scalar::f32 ? 4 : t == Scalar::f64 ? 8 : t == Scalar::label ? 1 : scalar_width(t);
}
constexpr Scalar word_type(std::string_view name) {
    return name == "f32" ? Scalar::f32 : name == "f64" ? Scalar::f64 : scalar_type(name);
}
constexpr bool scalar_promotes(Scalar from, Scalar to) {
    if (!integer_scalar(from) || !integer_scalar(to))
        return false;
    return signed_scalar(from) == signed_scalar(to)
               ? scalar_width(from) <= scalar_width(to)
               : signed_scalar(to) && scalar_width(from) < scalar_width(to);
}
inline constexpr unsigned max_state_fields = 4;
struct RecurrenceShape {
    Scalar state{}, input{};
    bool scan = false, countdown = false;
    Scalar output{}; // Independent map when present. A missing left input denotes a monad.
    bool mapping() const {
        return output != Scalar::none;
    }
    unsigned encode() const {
        return unsigned(state) | (unsigned(input) << 8) | (unsigned(scan) << 16) |
               (unsigned(countdown) << 17) | (unsigned(output) << 18);
    }
    static RecurrenceShape read(unsigned x) {
        return {Scalar(x & 255), Scalar((x >> 8) & 255), bool(x & (1 << 16)), bool(x & (1 << 17)),
                Scalar((x >> 18) & 255)};
    }
};
} // namespace hap
