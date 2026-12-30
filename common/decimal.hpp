#pragma once
#include <charconv>
#include <cmath>
#include <string_view>
#include <type_traits>
#ifdef HAP_LOCALE_FLOAT_INPUT
#include <cstdlib>
#include <locale.h>
#include <string>
#ifdef __APPLE__
#include <xlocale.h>
#endif
#endif

namespace hap {
// All callers consume one complete decimal token, with no trailing input.
template <class T> bool parse_decimal(std::string_view text, T& out) {
    if (text.empty())
        return false;
    T value{};
    const auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end)
        return false;
    if constexpr (std::is_floating_point_v<T>)
        if (!std::isfinite(value))
            return false;
    out = value;
    return true;
}

#ifdef HAP_LOCALE_FLOAT_INPUT
namespace detail {
struct DecimalLocale {
    locale_t id = newlocale(LC_NUMERIC_MASK, "C", nullptr);
    ~DecimalLocale() {
        if (id)
            freelocale(id);
    }
};
} // namespace detail

// Some Apple libc++ releases implement integer from_chars only. Parse at
// the requested precision and never change the process or thread locale.
template <class T>
    requires std::is_floating_point_v<T>
bool parse_decimal(std::string_view text, T& out) {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>);
    static const detail::DecimalLocale locale;
    if (!locale.id || text.empty() || text.front() == '+' ||
        text.find_first_not_of("0123456789-+.eE") != text.npos)
        return false;
    const std::string input(text);
    char* end = nullptr;
    T value;
    if constexpr (std::is_same_v<T, float>)
        value = strtof_l(input.c_str(), &end, locale.id);
    else
        value = strtod_l(input.c_str(), &end, locale.id);
    if (end != input.c_str() + input.size() || !std::isfinite(value))
        return false;
    // libc may report ERANGE for a correctly rounded subnormal. Reject
    // underflow only if a nonzero significand rounds all the way to zero.
    if (value == 0 && text.substr(0, text.find_first_of("eE")).find_first_of("123456789") != text.npos)
        return false;
    out = value;
    return true;
}
#endif
} // namespace hap
