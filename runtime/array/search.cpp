#include "array/keys.hpp"
#include "array/pattern.hpp"
#include "array/lookup.hpp"
#include "core/record_access.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace hap::rt {
namespace {
Table table(const V& x) {
    Table idx;
    for (size_t i = 0, n = x.size(); i < n; ++i)
        idx.try_emplace(Key{&x, i}, i);
    return idx;
}
V byte_lookup(const V& x, const V& y) {
    const auto keys = elements<uint8_t>(x), queries = elements<uint8_t>(y);
    if (y.scalar()) {
        if (keys.empty())
            return location(unknown);
        auto hit = static_cast<const uint8_t*>(std::memchr(keys.data(), queries.front(), keys.size()));
        return location(hit ? size_t(hit - keys.data()) : unknown);
    }
    std::array<size_t, 256> first;
    first.fill(unknown);
    for (size_t i = keys.size(); i-- > 0;)
        first[keys[i]] = i;
    auto out = allocate(form(Kind::alternative), y.shape);
    for (size_t i = 0; i < queries.size(); ++i)
        assign(out, i, location(first[queries[i]]));
    return out;
}
} // namespace

V lookup_keys(const V& x, const V& y) {
    vector_keys(x);
    like_keys(x, y);
    if (x.form || y.form)
        return form(Kind::alternative, y.shape);
    if (x.kind == Kind::u8 || x.kind == Kind::flag)
        return byte_lookup(x, y);
    if (borrowed(x) || borrowed(y))
        return lookup_keys(materialize(x), materialize(y));
    if (y.scalar()) {
        const Key key{&y, 0};
        for (size_t i = 0, n = x.size(); i < n; ++i)
            if (Key{&x, i} == key)
                return location(i);
        return location(unknown);
    }
    auto idx = table(x);
    auto out = allocate(form(Kind::alternative), y.shape);
    for (size_t i = 0, n = y.size(); i < n; ++i) {
        auto it = idx.find(Key{&y, i});
        assign(out, i, location(it == idx.end() ? unknown : it->second));
    }
    return out;
}

namespace {
enum class Set { combine, both, except };
V set(Set op, const V& x, const V& y) {
    if (op == Set::combine && x.form && y.form && (x.kind == Kind::record || x.kind == Kind::alternative)) {
        Cells alternatives;
        for (auto t : {&x, &y}) {
            if (t->kind == Kind::alternative) {
                for (auto& item : t->get<Cells>())
                    alternatives.push_back(item);
            } else if (t->kind == Kind::record)
                alternatives.push_back(*t);
            else
                throw std::invalid_argument("alternatives must be records");
        }
        auto out = stored(Kind::alternative, std::move(alternatives));
        out.form = true;
        return out;
    }
    if (x.scalar() && (x.kind == Kind::record || x.kind == Kind::unit)) {
        if (op == Set::combine)
            return overlay(x, y);
        return select_fields(x, y, op == Set::both);
    }
    vector_keys(x);
    vector_keys(y);
    like_keys(x, y);
    if (x.shape[0].name != y.shape[0].name)
        throw std::invalid_argument("set axis names differ");
    auto shape = x.shape;
    if (x.form || y.form) {
        auto t = describe_value(x);
        t.shape[0].length = unknown;
        return t;
    }
    auto right = op == Set::combine ? Table{} : table(y);
    Table seen;
    std::vector<Key> keep;
    const auto select = [&](P input) {
        for (size_t i = 0, n = input->size(); i < n; ++i) {
            const Key key{input, i};
            if (op == Set::except) {
                if (!right.contains(key))
                    keep.push_back(key);
            } else if ((op == Set::combine || right.contains(key)) && seen.emplace(key, i).second)
                keep.push_back(key);
        }
    };
    select(&x);
    if (op == Set::combine && &x != &y)
        select(&y);
    shape[0].length = keep.size();
    auto out = allocate(element_form(x), shape);
    for (size_t i = 0; i < keep.size(); ++i)
        assign(out, i, *keep[i].input, keep[i].i);
    return out;
}
V search(const V& pattern, const V& data) {
    patterns::validate(pattern, data);
    if (pattern.form || data.form)
        return form(Kind::flag, data.shape);
    Flags flags(data.size(), 0);
    patterns::starts(pattern, data, true, [&](size_t pos) { flags[pos] = 1; });
    return stored(Kind::flag, std::move(flags), data.shape);
}
V locations(const V& pattern, const V& data, bool count) {
    patterns::validate(pattern, data);
    if (pattern.form || data.form)
        return form(Kind::integer, count ? Shape{} : vector_shape(unknown));
    size_t found = 0;
    Numbers positions;
    patterns::starts(pattern, data, true, [&](size_t pos) {
        ++found;
        if (!count)
            positions.emplace_back(Integer::natural(pos));
    });
    if (count)
        return natural(found);
    return stored(Kind::integer, std::move(positions), vector_shape(found));
}
} // namespace
HAP_ENTRY P hp_lookup(P a, P b, P, Site s) {
    return result(s, [&] { return lookup_keys(*a, *b); });
}
HAP_ENTRY P hp_member(P a, P b, P, Site s) {
    return result(s, [&] {
        vector_keys(*b);
        like_keys(*b, *a);
        return membership(*b, *a, false, false, false);
    });
}
HAP_ENTRY P hp_union(P a, P b, P, Site s) {
    return result(s, [&] { return set(Set::combine, *a, *b); });
}
HAP_ENTRY P hp_intersection(P a, P b, P, Site s) {
    return result(s, [&] { return set(Set::both, *a, *b); });
}
HAP_ENTRY P hp_without(P a, P b, P, Site s) {
    return result(s, [&] { return set(Set::except, *a, *b); });
}
HAP_ENTRY P hp_search(P a, P b, P, Site s) {
    return result(s, [&] { return search(*a, *b); });
}
HAP_ENTRY P hp_pattern_first(P a, P b, Site search_site, Site) {
    return result(search_site, [&] {
        patterns::validate(*a, *b);
        if (a->form || b->form)
            return form(Kind::alternative);
        auto first = unknown;
        patterns::starts<true>(*a, *b, true, [&](size_t pos) { first = pos; });
        return location(first);
    });
}
HAP_ENTRY P hp_pattern_indices(P a, P b, Site search_site, Site) {
    return result(search_site, [&] { return locations(*a, *b, false); });
}
HAP_ENTRY P hp_pattern_count(P a, P b, Site search_site, Site) {
    return result(search_site, [&] { return locations(*a, *b, true); });
}
} // namespace hap::rt
