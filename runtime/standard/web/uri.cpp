#include "standard/data/library.hpp"
#include "standard/web/uri.hpp"
#include "standard/data/unicode.hpp"
#include "standard/network/address.hpp"

namespace hap::rt::lib {
namespace {
using View = std::string_view;
bool unreserved(char c) {
    return ascii_letter(c) || ascii_digit(c) || View("-._~").find(c) != View::npos;
}
bool subdelim(char c) {
    return View("!$&'()*+,;=").find(c) != View::npos;
}
bool percent(View s, size_t i) {
    return s.size() - i >= 3 && hex_digit(s[i + 1]) >= 0 && hex_digit(s[i + 2]) >= 0;
}
std::optional<size_t> component(View s, size_t at, View extras, bool allow_escape = true) {
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (unreserved(c) || subdelim(c) || extras.find(c) != View::npos)
            continue;
        if (allow_escape && c == '%' && percent(s, i))
            i += 2;
        else
            return at + i;
    }
    return {};
}
std::optional<size_t> authority(View s, size_t at) {
    auto user = s.find('@');
    if (user != s.npos) {
        if (auto bad = component(s.substr(0, user), at, ":"))
            return bad;
        s.remove_prefix(user + 1);
        at += user + 1;
    }
    size_t end;
    if (s.starts_with('[')) {
        auto close = s.find(']');
        if (close == s.npos || close <= 1)
            return at;
        auto inner = s.substr(1, close - 1);
        if (inner.starts_with('v') || inner.starts_with('V')) {
            auto dot = inner.find('.');
            if (dot == inner.npos || dot < 2 || dot + 1 == inner.size())
                return at + 1;
            for (size_t i = 1; i < dot; ++i)
                if (hex_digit(inner[i]) < 0)
                    return at + i + 1;
            if (auto bad = component(inner.substr(dot + 1), at + dot + 2, ":", false))
                return bad;
        } else {
            if (!ip::ipv6(inner))
                return at + 1;
        }
        end = close + 1;
        if (end < s.size() && s[end] != ':')
            return at + end;
    } else {
        end = s.find(':');
        if (auto bad = component(s.substr(0, end), at, ""))
            return bad;
        if (end == s.npos)
            return {};
    }
    for (size_t i = end + 1; i < s.size(); ++i)
        if (!ascii_digit(s[i]))
            return at + i;
    return {};
}
} // namespace
// The host adapters enforce these checks even on manually constructed
// request data. Public reference parsing and resolution live in uri.hap.
std::optional<size_t> parse_uri(View s, Uri& u) {
    u = {};
    auto delimiter = s.find_first_of(":/?#");
    size_t at = 0;
    if (delimiter != s.npos && s[delimiter] == ':') {
        if (!delimiter || !ascii_letter(s[0]))
            return 0;
        for (size_t i = 1; i < delimiter; ++i)
            if (!ascii_letter(s[i]) && !ascii_digit(s[i]) && View("+-.").find(s[i]) == View::npos)
                return i;
        u.scheme = s.substr(0, delimiter);
        at = delimiter + 1;
    }
    if (s.substr(at).starts_with("//")) {
        u.has_authority = true;
        at += 2;
        const auto end = s.find_first_of("/?#", at);
        u.authority = s.substr(at, end - at);
        if (auto bad = authority(u.authority, at))
            return bad;
        at += u.authority.size();
    }
    auto end = s.find_first_of("?#", at);
    u.path = s.substr(at, end - at);
    if (auto bad = component(u.path, at, ":@/"))
        return bad;
    at += u.path.size();
    if (at < s.size() && s[at] == '?') {
        u.has_query = true;
        ++at;
        u.query = s.substr(at, s.find('#', at) - at);
        if (auto bad = component(u.query, at, ":@/?"))
            return bad;
        at += u.query.size();
    }
    if (at < s.size()) {
        u.has_fragment = true;
        u.fragment = s.substr(++at);
        if (auto bad = component(u.fragment, at, ":@/?"))
            return bad;
    }
    return {};
}
V unescape(View s) {
    std::string out;
    std::vector<size_t> positions;
    for (size_t i = 0; i < s.size(); ++i) {
        positions.push_back(i);
        if (s[i] == '%') {
            if (!percent(s, i))
                return tag("invalid", natural(scalar_count(s.substr(0, i))));
            out += static_cast<char>(hex_digit(s[i + 1]) * 16 + hex_digit(s[i + 2]));
            i += 2;
        } else
            out += s[i];
    }
    auto invalid_at = invalid_utf8(out);
    if (invalid_at != out.npos)
        return tag("invalid", natural(scalar_count(s.substr(0, positions[invalid_at]))));
    return tag("decoded", text(std::move(out)));
}
std::string escape(View s) {
    constexpr View chars = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (unreserved(static_cast<char>(c)))
            out += static_cast<char>(c);
        else {
            out += '%';
            out += chars[c >> 4];
            out += chars[c & 15];
        }
    }
    return out;
}

} // namespace hap::rt::lib
