#include "array/keys.hpp"
#include "array/boundary.hpp"
#include "core/slice.hpp"
#include "core/word_output.hpp"

#include <cstring>
#include "core/fixed.hpp"
#include "array/radix.hpp"
#include "core/filter.hpp"

#include <algorithm>
#include <numeric>

namespace hap::rt {
namespace {
using Order = std::vector<size_t>;

template <class T> Order numeric(const std::vector<T>& values, bool descending) {
    using U = decltype(radix::key(T{}, false));
    std::vector<U> keys;
    keys.reserve(values.size());
    for (auto x : values)
        keys.push_back(radix::key(x, descending));
    return radix::order(keys);
}

void validate_keys(const V& data) {
    vector_keys(data);
    if (data.kind > Kind::character || (data.kind == Kind::any && data.size()))
        throw std::invalid_argument("grade requires ordered keys");
}
} // namespace

Order permutation(const V& data, bool descending) {
    validate_keys(data);
    if (data.form)
        throw std::logic_error("a form has no permutation data");
    if (fixed(data.kind))
        return with_fixed(data.kind,
                          [&]<class T> { return numeric(data.get<std::vector<T>>(), descending); });
    switch (data.kind) {
    case Kind::f32:
        return numeric(data.get<Singles>(), descending);
    case Kind::f64:
        return numeric(data.get<Doubles>(), descending);
    case Kind::flag: {
        const auto& flags = data.get<Flags>();
        const auto first = static_cast<uint8_t>(descending);
        size_t next[2]{};
        next[!first] = std::count(flags.begin(), flags.end(), first);
        Order result(flags.size());
        for (size_t i = 0; i < flags.size(); ++i)
            result[next[flags[i]]++] = i;
        return result;
    }
    case Kind::integer: {
        const auto& values = data.get<Numbers>();
        std::vector<uint32_t> keys;
        keys.reserve(values.size());
        for (const auto& x : values) {
            int64_t small;
            if (!x.n.small_operand(small))
                break;
            keys.push_back(radix::key(static_cast<int32_t>(small), descending));
        }
        if (keys.size() == values.size())
            return radix::order(keys);
        std::vector<uint64_t> wide;
        wide.reserve(values.size());
        for (const auto& x : values) {
            int64_t value;
            if (!x.n.fits_signed(value))
                break;
            wide.push_back(radix::key(value, descending));
        }
        if (wide.size() == values.size())
            return radix::order(wide);
        break;
    }
    default:
        break;
    }
    Order order(data.size());
    std::iota(order.begin(), order.end(), size_t{});
    std::stable_sort(order.begin(), order.end(), [&](size_t i, size_t j) {
        const auto d = compare_at(data, i, data, j);
        return descending ? d > 0 : d < 0;
    });
    return order;
}

namespace {
using selection::Filter;

template <class T> size_t rank_of(const std::vector<T>& data, size_t pos, Filter<T> before, Filter<T> after) {
    const auto* target = data.data() + pos;
    // NaN sorts last in both directions. All earlier entries precede
    // this NaN, as do the non-NaN entries that follow it.
    if constexpr (std::is_floating_point_v<T>) {
        if (std::isnan(*target)) {
            size_t rank = pos;
            for (size_t j = pos + 1; j < data.size(); ++j)
                rank += !std::isnan(data[j]);
            return rank;
        }
    }
    // Include ties before the target, exclude them after it. Use the
    // original data for both counts so equal signed zeros stay tied.
    return selection::count_matches(before, target, data.data(), pos) +
           selection::count_matches(after, target, target + 1, data.size() - pos - 1);
}

template <class T> P rank_at(P keys, P index, Filter<T> before, Site site, Filter<T> after, bool reverse) {
    return result(site, [&] {
        const auto n = keys->size();
        const V frame{Kind::integer, vector_shape(n), keys->form, {}};
        auto selection = positions(frame, *index, "");
        if (keys->form || index->form)
            return form(Kind::integer, selection.shape);
        const auto& data = keys->get<std::vector<T>>();
        Numbers output;
        output.reserve(selection.positions.size());
        for (auto i : selection.positions)
            output.emplace_back(Integer::natural(rank_of(data, reverse ? n - 1 - i : i, before, after)));
        return stored(Kind::integer, std::move(output), std::move(selection.shape));
    });
}
V grade(const V& data, bool descending, P amount = nullptr) {
    validate_keys(data);
    if (data.form)
        return form(Kind::integer, vector_shape(data.size()));
    auto order = partial_permutation(data, descending, amount);
    return integers(order, vector_shape(order.size()));
}
// Choose the first crossing on a sorted vector. On an arbitrary
// vector the same midpoint rule still returns a local boundary.
// Results always have the shape and axis names of the probes.
template <class T> size_t crossing(const std::vector<T>& keys, const T& query, bool down) {
    auto before = [down](const T& key, const T& probe) {
        if constexpr (std::is_floating_point_v<T>)
            return radix::key(key, down) < radix::key(probe, down);
        else
            return down ? key > probe : key < probe;
    };
    size_t lo = 0, hi = keys.size();
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (before(keys[mid], query))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
template <class F> auto ordered_type(Kind kind, F f) {
    if (fixed(kind))
        return with_fixed(kind, f);
    switch (kind) {
    case Kind::f32:
        return f.template operator()<float>();
    case Kind::f64:
        return f.template operator()<double>();
    case Kind::flag:
        return f.template operator()<uint8_t>();
    case Kind::character:
        return f.template operator()<uint32_t>();
    case Kind::text:
        return f.template operator()<std::string>();
    case Kind::integer:
    case Kind::rational:
        return f.template operator()<Exact>();
    default:
        throw std::logic_error("unhandled ordered key type");
    }
}
V boundary(const V& keys, const V& probes, bool down) {
    validate_keys(keys);
    if (probes.kind > Kind::character || (probes.kind == Kind::any && probes.size()))
        throw std::invalid_argument("grade requires ordered keys");
    if (keys.kind != Kind::any && probes.kind != Kind::any)
        like_keys(keys, probes);
    if (keys.form || probes.form)
        return form(Kind::integer, probes.shape);
    if (!keys.size() || !probes.size())
        return allocate(form(Kind::integer), probes.shape);
    return ordered_type(keys.kind, [&]<class T> {
        const auto& data = keys.get<std::vector<T>>();
        const auto& values = probes.get<std::vector<T>>();
        Numbers out;
        out.reserve(values.size());
        for (const auto& query : values)
            out.emplace_back(Integer::natural(crossing(data, query, down)));
        return stored(Kind::integer, std::move(out), probes.shape);
    });
}
V gather_order(const V& data, const Order& order, std::string_view axis = {}, P amount = nullptr) {
    // All positions in the complete permutation are in [0,n). A short
    // target still goes through the original exact-index diagnostics.
    const auto dim = axis_index(data.shape, axis);
    const auto length = data.shape[dim].length;
    if (data.form || order.size() > length || length > INT64_MAX)
        return select(data, integers(order, vector_shape(order.size())), axis);
    // Take always refers to the leading dimension, even if a named
    // selection gathered along a different one.
    const auto [count, tail] = selection::take_limit(dim ? nullptr : amount, order.size());
    const auto start = tail ? order.size() - count : 0;
    auto shape = data.shape;
    shape[dim] = {shape[dim].name, count, {}};
    return gather_axis(data, std::move(shape), dim, std::span(order).subspan(start, count));
}

struct Permutation final : Opaque {
    size_t length;
    bool symbolic;
    Order positions;
    V original;
    size_t prefix = 0;
    bool down = false;
    Permutation(const V& keys, bool descending, P a = nullptr, P b = nullptr)
        : length(keys.size()), symbolic(keys.form), down(descending) {
        if (symbolic) {
            validate_keys(keys);
            return;
        }
        if (!a) {
            positions = permutation(keys, down);
            return;
        }
        validate_keys(keys);
        size_t suffix = 0;
        for (auto hint : {a, b})
            if (hint) {
                const auto [count, tail] = selection::take_limit(hint, length);
                auto& bound = tail ? suffix : prefix;
                bound = std::max(bound, count);
            }
        positions = permutation_ends(keys, down, prefix, suffix);
        if (positions.size() < length)
            original = keys;
    }
    V apply(const V& data, std::string_view axis, P amount = nullptr) const {
        if (symbolic)
            return select(data, form(Kind::integer, vector_shape(length)), axis);
        if (positions.size() < length) {
            // Validate against the full permutation even for zero take.
            // A short column needs the original first bad index. Forms
            // and non-leading axes retain the full selector's semantics.
            const auto [count, tail] = selection::take_limit(amount, length);
            if (data.form || axis_index(data.shape, axis) != 0 || data.shape[0].length < length ||
                data.shape[0].length > INT64_MAX || count > (tail ? positions.size() - prefix : prefix))
                return gather_order(data, permutation(original, down), axis, amount);
        }
        return gather_order(data, positions, axis, amount);
    }
    V values() const {
        return symbolic ? form(Kind::integer, vector_shape(length))
                        : integers(positions, vector_shape(length));
    }
    V read(const V& key, std::string_view axis) const {
        const V shape_only{Kind::integer, vector_shape(length), symbolic, {}};
        const auto selection = rt::positions(shape_only, key, axis);
        if (symbolic || key.form)
            return form(Kind::integer, selection.shape);
        Numbers output;
        output.reserve(selection.positions.size());
        for (auto i : selection.positions)
            output.emplace_back(Integer::natural(positions[i]));
        return stored(Kind::integer, std::move(output), selection.shape);
    }
    V compose(const Permutation& key, std::string_view axis) const {
        if (key.symbolic || symbolic || key.length > length || !axis.empty())
            return read(key.values(), axis);
        Numbers out;
        out.reserve(key.length);
        for (auto i : key.positions)
            out.emplace_back(Integer::natural(positions[i]));
        return stored(Kind::integer, std::move(out), vector_shape(key.length));
    }
    Permutation(size_t n, bool is_form) : length(n), symbolic(is_form) {}
    Permutation ranks(bool descending) const {
        Permutation inverse(length, symbolic);
        if (symbolic)
            return inverse;
        // A grade is a permutation of 0..n-1. Its ascending grade is
        // exactly its inverse. Its descending grade reverses the inverse.
        inverse.positions.resize(length);
        for (size_t i = 0; i < length; ++i) {
            const auto v = positions[i];
            inverse.positions[descending ? length - 1 - v : v] = i;
        }
        return inverse;
    }
};
const Permutation& order_plan(P plan) {
    return static_cast<const Permutation&>(*plan->get<Resource>());
}
V order_length(size_t n) {
    return n == unknown ? form(Kind::integer) : natural(n);
}
P prepare(P keys, bool descending, Site site, P a = nullptr, P b = nullptr) {
    return result(site, [&] {
        return stored(Kind::opaque, Resource(std::make_shared<Permutation>(*keys, descending, a, b)));
    });
}
P order_by(P data, P keys, bool descending, Site grade_site, Site selection_site, P amount = nullptr) {
    // The general selector handles all exceptional cases, including
    // exact index diagnostics for short target arrays.
    if (keys->form || data->form || data->scalar() || keys->shape.size() != 1 ||
        keys->size() > data->shape[0].length || data->shape[0].length > INT64_MAX) {
        auto indices = at(grade_site, [&] { return grade(*keys, descending); });
        return result(selection_site, [&] { return select(*data, indices); });
    }
    auto order = at(grade_site, [&] {
        validate_keys(*keys);
        return partial_permutation(*keys, descending, amount);
    });
    return result(selection_site, [&] { return gather_order(*data, order); });
}
} // namespace
HAP_ENTRY P hp_perm_up(P, P keys, P, Site s) {
    return prepare(keys, false, s);
}
HAP_ENTRY P hp_perm_down(P, P keys, P, Site s) {
    return prepare(keys, true, s);
}
HAP_ENTRY P hp_perm_ends_up(P a, P keys, P b, Site s) {
    return prepare(keys, false, s, a, b);
}
HAP_ENTRY P hp_perm_ends_down(P a, P keys, P b, Site s) {
    return prepare(keys, true, s, a, b);
}
HAP_ENTRY P hp_perm_gather(P data, P plan, const char* axis, Site s) {
    return result(s, [&] { return order_plan(plan).apply(*data, axis); });
}
HAP_ENTRY P hp_perm_take(P data, P plan, const char* axis, Site s, P amount) {
    return result(s, [&] { return order_plan(plan).apply(*data, axis, amount); });
}
HAP_ENTRY P hp_perm_read(P data, P key, const char* axis, Site s) {
    return result(s, [&] { return order_plan(data).read(*key, axis); });
}
HAP_ENTRY P hp_perm_compose(P data, P key, const char* axis, Site s) {
    return result(s, [&] { return order_plan(data).compose(order_plan(key), axis); });
}
HAP_ENTRY P hp_perm_inverse(P, P plan, P, Site s) {
    return result(s, [&] {
        return stored(Kind::opaque, Resource(std::make_shared<Permutation>(order_plan(plan).ranks(false))));
    });
}
HAP_ENTRY P hp_perm_reversed_inverse(P, P plan, P, Site s) {
    return result(s, [&] {
        return stored(Kind::opaque, Resource(std::make_shared<Permutation>(order_plan(plan).ranks(true))));
    });
}
#define RANK_AT(T, kind)                                                                                     \
    HAP_ENTRY P hp_rank_at_##kind(P keys, P index, Filter<T> before, Site site, Filter<T> after) {          \
        return rank_at(keys, index, before, site, after, false);                                             \
    }                                                                                                        \
    HAP_ENTRY P hp_rank_at_back_##kind(P keys, P index, Filter<T> before, Site site, Filter<T> after) {     \
        return rank_at(keys, index, before, site, after, true);                                              \
    }
RANK_AT(int32_t, i32)
RANK_AT(float, f32)
RANK_AT(double, f64)
#undef RANK_AT
HAP_ENTRY P hp_rank_up(P, P plan, P, Site s) {
    return result(s, [&] { return order_plan(plan).ranks(false).values(); });
}
HAP_ENTRY P hp_rank_down(P, P plan, P, Site s) {
    return result(s, [&] { return order_plan(plan).ranks(true).values(); });
}
HAP_ENTRY P hp_perm_length(P, P plan, P, Site s) {
    return result(s, [&] { return order_length(order_plan(plan).length); });
}
HAP_ENTRY P hp_grade_length(P, P keys, P, Site s) {
    return result(s, [&] {
        validate_keys(*keys);
        return order_length(keys->size());
    });
}
HAP_ENTRY P hp_grade_sum(P, P keys, P, Site s) {
    return result(s, [&] {
        validate_keys(*keys);
        if (keys->form)
            return form(Kind::integer);
        return stored(Kind::integer, Numbers{Exact(binomial(keys->size(), 2))});
    });
}
HAP_ENTRY P hp_up(P, P data, P, Site s) {
    return result(s, [&] { return grade(*data, false); });
}
HAP_ENTRY P hp_down(P, P data, P, Site s) {
    return result(s, [&] { return grade(*data, true); });
}
// An unsupported shape or representation asks the caller to execute
// the original instructions. A failed search must not touch the value
// column, which may be absent or have an unrelated length.
HAP_ENTRY P hp_ordered_lookup(P row, P probe, uint64_t down, Site names) {
    if (row->kind != Kind::record || !row->scalar() || row->form || !probe->scalar() || probe->form ||
        probe->kind <= Kind::any || probe->kind > Kind::character)
        return nullptr;
    auto word = [&]() {
        auto name = std::string_view(names);
        names += name.size() + 1;
        return name;
    };
    auto member = [&](std::string_view name) -> P {
        const auto& fields = row->get<Fields>();
        auto found = fields.find(name);
        if (found == fields.end() || found->second.form || found->second.shape.size() != 1)
            return nullptr;
        return &found->second;
    };
    auto keys = member(word());
    if (!keys || keys->kind != probe->kind)
        return nullptr;
    auto column = word(), gap = word(), hit = word();
    const auto i = ordered_type(keys->kind, [&]<class T> {
        return crossing(keys->get<std::vector<T>>(), probe->get<std::vector<T>>().front(), down != 0);
    });
    if (i == keys->size() || !(Key{keys, i} == Key{probe, 0}))
        return keep(tag(std::string(gap), natural(i)));
    auto items = member(column);
    if (!items || i >= items->size())
        return nullptr;
    auto value = cell(*items, i);
    if (value.form)
        return nullptr;
    return keep(tag(std::string(hit), std::move(value)));
}
HAP_ENTRY P hp_insert_up(P keys, P queries, P, Site site) {
    return result(site, [&] { return boundary(*keys, *queries, false); });
}
HAP_ENTRY P hp_insert_down(P keys, P queries, P, Site site) {
    return result(site, [&] { return boundary(*keys, *queries, true); });
}
namespace {
template <class T, size_t Width>
bool interval_words(const V& keys, const V& queries, const V& table, V& result, bool down) {
    auto probes = elements<T>(queries);
    BoundarySearch<T> lookup(elements<T>(keys), probes.size(), down);
    const auto* src = static_cast<const uint8_t*>(input_data(table));
    auto* out = static_cast<uint8_t*>(writable_words(result));
    const auto length = table.size();
    for (size_t i = 0; i < probes.size(); ++i) {
        const auto pos = lookup(probes[i]);
        if (pos >= length)
            return false;
        std::memcpy(out + i * Width, src + pos * Width, Width);
    }
    return true;
}

P interval(P keys, P queries, P table, Site sites, bool down) {
    const auto select_site = sites + std::strlen(sites) + 1;
    if (fixed(keys->kind) && queries->kind == keys->kind && keys->shape.size() == 1 &&
        queries->shape.size() <= 1 && table->shape.size() == 1 && !keys->form && !queries->form &&
        !table->form && (fixed(table->kind) || floating(table->kind) || table->kind == Kind::flag)) {
        auto matched = at(select_site, [&] {
            auto axes = table->shape;
            if (queries->scalar())
                axes.clear();
            else
                axes[0] = {axes[0].name, queries->size(), {}};
            auto out = word_output(table->kind, std::move(axes));
            bool ok = with_fixed(keys->kind, [&]<class T> {
                switch (table->kind) {
                case Kind::flag:
                case Kind::u8:
                case Kind::i8:
                    return interval_words<T, 1>(*keys, *queries, *table, out, down);
                case Kind::u16:
                case Kind::i16:
                    return interval_words<T, 2>(*keys, *queries, *table, out, down);
                case Kind::f32:
                case Kind::u32:
                case Kind::i32:
                    return interval_words<T, 4>(*keys, *queries, *table, out, down);
                default:
                    return interval_words<T, 8>(*keys, *queries, *table, out, down);
                }
            });
            return ok ? std::move(out) : V{};
        });
        if (matched.payload)
            return keep(std::move(matched));
    }
    auto indices = at(sites, [&] { return boundary(*keys, *queries, down); });
    return result(select_site, [&] { return select(*table, indices, ""); });
}
} // namespace
HAP_ENTRY P hp_interval_up(P keys, P queries, P table, Site sites) {
    return interval(keys, queries, table, sites, false);
}
HAP_ENTRY P hp_interval_down(P keys, P queries, P table, Site sites) {
    return interval(keys, queries, table, sites, true);
}
HAP_ENTRY P hp_order_up(P data, P keys, Site grade_site, Site selection_site) {
    return order_by(data, keys, false, grade_site, selection_site);
}
HAP_ENTRY P hp_order_down(P data, P keys, Site grade_site, Site selection_site) {
    return order_by(data, keys, true, grade_site, selection_site);
}
HAP_ENTRY P hp_partial_up(P amount, P data, P, Site site) {
    return result(site, [&] { return grade(*data, false, amount); });
}
HAP_ENTRY P hp_partial_down(P amount, P data, P, Site site) {
    return result(site, [&] { return grade(*data, true, amount); });
}
HAP_ENTRY P hp_partial_order_up(P data, P keys, Site grade_site, Site selection_site, P amount) {
    return order_by(data, keys, false, grade_site, selection_site, amount);
}
HAP_ENTRY P hp_partial_order_down(P data, P keys, Site grade_site, Site selection_site, P amount) {
    return order_by(data, keys, true, grade_site, selection_site, amount);
}
} // namespace hap::rt
