#include "common/literal.hpp"

#include <bit>
#include "common/decimal.hpp"
#include <stdexcept>

namespace hap {
bool builtin_form(std::string_view name) {
    for (auto f : builtin_forms)
        if (name == f)
            return true;
    return false;
}

namespace {
template <class T> T convert(std::string_view text) {
    T value{};
    if (!parse_decimal(text, value))
        throw std::invalid_argument("out of range or malformed literal");
    return value;
}
} // namespace
Number number(std::string spelling) {
    for (auto i = spelling.find("¯"); i != spelling.npos; i = spelling.find("¯"))
        spelling.replace(i, std::string_view("¯").size(), "-");
    if (spelling.starts_with("0x") || spelling.starts_with("-0x"))
        return {"ℤ", 0, spelling};
    const auto suffix = spelling.find_first_of("iuf");
    if (suffix == spelling.npos) {
        const auto sep = spelling.find('r');
        if (sep != spelling.npos && spelling.find_first_not_of('0', sep + 1) == spelling.npos)
            throw std::invalid_argument("zero denominator");
        return {spelling.find_first_of(".er") == spelling.npos ? "ℤ" : "ℚ", 0, spelling};
    }
    const auto form = spelling.substr(suffix);
    const auto text = spelling.substr(0, suffix);
    if (!builtin_form(form))
        throw std::invalid_argument("unknown numeric suffix " + form);
    if (form == "f32")
        return {form, std::bit_cast<uint32_t>(convert<float>(text)), {}};
    if (form == "f64")
        return {form, std::bit_cast<uint64_t>(convert<double>(text)), {}};
    const unsigned bits = convert<unsigned>(form.substr(1));
    if (form.front() == 'i') {
        const int64_t value = convert<int64_t>(text);
        if (bits < 64) {
            const int64_t limit = int64_t{1} << (bits - 1);
            if (value < -limit || value >= limit)
                throw std::invalid_argument("literal does not fit " + form);
        }
        return {form, static_cast<uint64_t>(value), {}};
    }
    const uint64_t value = convert<uint64_t>(text);
    if (bits < 64 && value >= (uint64_t{1} << bits))
        throw std::invalid_argument("literal does not fit " + form);
    return {form, value, {}};
}
} // namespace hap
