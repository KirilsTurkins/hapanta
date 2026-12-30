#include "hir/verify.hpp"

#include "common/names.hpp"

#include <algorithm>
#include <charconv>

namespace hap::hir {
std::string NameId::key() const {
    return (verb ? "V$" : "v$") + std::to_string(index);
}
NameId name_id(std::string_view key) {
    if ((!key.starts_with("V$") && !key.starts_with("v$")) || key.size() < 3 || key[2] == '0')
        return {};
    uint32_t index = 0;
    const auto [end, error] = std::from_chars(key.data() + 2, key.data() + key.size(), index);
    if (error != std::errc{} || end != key.data() + key.size() || index > limit::terms)
        return {};
    return {index, key[0] == 'V'};
}

bool identifier(std::string_view name, bool private_keys) {
    if (name.empty() || name.size() > limit::identifier)
        return false;
    if (private_keys && name_id(name).index)
        return true;
    bool first = true;
    while (!name.empty()) {
        const auto rune = scalar(name, {});
        if (!names::letter(rune.cp) && (first || !names::digit(rune.cp)))
            return false;
        first = false;
        name.remove_prefix(rune.bytes);
    }
    return true;
}
void unicode(std::string_view text) {
    while (!text.empty())
        text.remove_prefix(scalar(text, {}).bytes);
}

// The exact integer/rational spelling is an arbitrary-precision value.
// Validate its entire grammar before calling the shared numeric decoder,
// which also validates widths, rounding, ranges and zero denominators.
Number checked_number(std::string_view spelling) {
    auto reject = [] { throw std::invalid_argument("invalid HIR numeric literal"); };
    if (spelling.empty() || spelling.size() > 65536)
        reject();
    auto rest = spelling;
    auto take = [&](std::string_view prefix) {
        if (!rest.starts_with(prefix))
            return false;
        rest.remove_prefix(prefix.size());
        return true;
    };
    auto digits = [&] {
        const auto n = rest.find_first_not_of("0123456789");
        if (n == 0 || rest.empty())
            reject();
        rest.remove_prefix(std::min(n, rest.size()));
    };
    take("¯");
    if (take("0x")) {
        if (rest.empty() || rest.find_first_not_of("0123456789abcdefABCDEF") != rest.npos)
            reject();
    } else {
        digits();
        if (take("r")) {
            digits();
        } else {
            if (take("."))
                digits();
            if (take("e")) {
                take("¯");
                digits();
            }
            if (take("i") || take("u") || take("f"))
                digits();
        }
        if (!rest.empty())
            reject();
    }
    return number(std::string(spelling));
}
} // namespace hap::hir
