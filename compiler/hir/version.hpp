#pragma once

#include <charconv>
#include <string>
#include <string_view>

namespace hap::hir {
// Shared by source workflows and release admission. An application ID also
// has to be suitable for use as a filename on every supported host.
inline bool release_label(std::string_view s) {
    constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    return !s.empty() && s.size() <= 80 && letters.find(s.front()) != letters.npos && s.back() != '.' &&
           s.find("..") == s.npos &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == s.npos;
}
inline bool application_id(std::string_view id) {
    if (!release_label(id))
        return false;
    auto base = std::string(id.substr(0, id.find('.')));
    for (auto& c : base)
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
    return base != "CON" && base != "AUX" && base != "NUL" && base != "PRN" &&
           !(base.size() == 4 && (base.starts_with("COM") || base.starts_with("LPT")) && base[3] >= '1' &&
             base[3] <= '9');
}

// A library release is the exact text of its numeric tag. In particular
// "1.5" and "1.5.0" are distinct identities. No ranges or normalization.
inline bool library_version(std::string_view input) {
    for (unsigned part = 0; part < 3; ++part) {
        if (input.empty())
            return false;
        unsigned value{};
        const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value);
        if (error != std::errc{} || (input.front() == '0' && end != input.data() + 1))
            return false;
        input.remove_prefix(static_cast<size_t>(end - input.data()));
        if (input.empty())
            return part >= 1;
        if (input.front() != '.')
            return false;
        input.remove_prefix(1);
    }
    return false;
}
} // namespace hap::hir
