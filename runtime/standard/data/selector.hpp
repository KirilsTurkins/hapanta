#pragma once
#include "core/record_access.hpp"
#include "standard/data/sequence.hpp"

namespace hap::rt::lib {
inline std::string selector(const V& x) {
    return field_path(x);
}
inline V selected(const V& x, std::string_view path) {
    return selected_field(x, path);
}
inline bool comparable(const V& x) {
    if (!x.scalar() || x.form)
        return false;
    if (x.kind == Kind::f32)
        return std::isfinite(x.get<Singles>()[0]);
    if (x.kind == Kind::f64)
        return std::isfinite(x.get<Doubles>()[0]);
    return exact(x.kind) || fixed(x.kind) || x.kind == Kind::text || x.kind == Kind::flag ||
           x.kind == Kind::character;
}
inline bool at_most(const V& l, const V& r) {
    return l.kind == r.kind && comparable(l) && comparable(r) && compare_at(l, 0, r, 0) <= 0;
}
inline bool boolean(const V& x) {
    if (x.kind == Kind::flag)
        return truth(x);
    auto n = index(x);
    require(n == 0 || n == 1, "expected flag, 0 or 1");
    return n == 1;
}
inline bool portable_name(std::string_view s) {
    return !s.empty() && s.size() <= 63 &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == s.npos;
}
} // namespace hap::rt::lib
