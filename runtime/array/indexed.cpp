#include "array/classify.hpp"
#include "array/lookup.hpp"
#include "core/columns.hpp"
#include "core/restart.hpp"

#include <algorithm>
#include <bit>
#include <mutex>

namespace hap::rt {
namespace {
// Dense integer keys need only one bounded subtraction per probe. The
// limits here guarantee that hit - low always fits in signed 64 bits.
bool small(const Key& key, int64_t& value) {
    const auto& x = *key.input;
    switch (x.kind) {
    case Kind::flag:
    case Kind::u8:
        value = x.get<Bytes>()[key.i];
        return true;
    case Kind::i32:
        value = x.get<Ints>()[key.i];
        return true;
    case Kind::integer:
        return x.get<Numbers>()[key.i].n.small_operand(value);
    default:
        return false;
    }
}
} // namespace

// The plan owns the same immutable storage as the closure. Never index
// the capture at definition time. An unused equation, an invalid query
// form or a form-only call must not read any key.
struct PreparedIndex {
    V keys;
    bool member;
    Site site;
    std::once_flag ready;
    std::vector<size_t> first;
    size_t duplicate = unknown;
    bool dense = false;
    Kind unpacked = Kind::any;
    int64_t low = 0;

    PreparedIndex(const V& x, bool membership, Site at) : keys(x), member(membership), site(at) {}

    // A vector of boxes can hold differently shaped cells. Only discard
    // the outer box for a proven uniform primitive scalar representation.
    static const V& inner(Key k) {
        const auto& box = k.input->scalar() ? *k.input : k.input->get<Cells>()[k.i];
        return box.get<Cells>().front();
    }
    Kind uniform() const {
        if (keys.kind != Kind::box)
            return Kind::any;
        const auto& type = keys.payload->element();
        if (!type.payload || type.kind != Kind::box || !type.scalar() || !type.form)
            return Kind::any;
        const auto& item = type.get<Cells>().front();
        if (!item.scalar() || !column_type(item.kind))
            return Kind::any;
        for (const auto& boxed : keys.get<Cells>()) {
            const auto& data = boxed.get<Cells>().front();
            if (!data.scalar() || data.form || data.kind != item.kind)
                return Kind::any;
        }
        return item.kind;
    }
    Key stored_key(size_t i) const {
        if (unpacked == Kind::any)
            return {&keys, i};
        return {&inner({&keys, i}), 0};
    }
    bool direct() {
        const auto n = keys.size();
        if (!n)
            return true;
        const size_t budget = std::min<size_t>(1u << 20, 2 * n + 256);
        int64_t lo = INT32_MAX, hi = INT32_MIN;
        for (size_t i = 0; i < n; ++i) {
            int64_t v;
            if (!small(stored_key(i), v))
                return false;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
            if (static_cast<size_t>(hi - lo) >= budget)
                return false;
        }
        low = lo;
        first.assign(static_cast<size_t>(hi - lo) + 1, unknown);
        for (size_t i = 0; i < n; ++i) {
            int64_t v = 0;
            small(stored_key(i), v);
            insert(first[static_cast<size_t>(v - lo)], i);
        }
        return true;
    }
    size_t slot(Key key) const {
        auto h = Hash{}(key);
        // Mix high bits into the low bits before masking, including the
        // sign of a floating zero and the exponent of an integral float.
        h = (h ^ (h >> 32)) * 0x9e3779b97f4a7c15ull;
        const auto mask = first.size() - 1;
        size_t pos = (h ^ (h >> 32)) & mask;
        while (first[pos] != unknown && !(stored_key(first[pos]) == key))
            pos = (pos + 1) & mask;
        return pos;
    }
    void insert(size_t& pos, size_t i) {
        if (pos == unknown)
            pos = i;
        else if (duplicate == unknown)
            duplicate = i;
    }
    void prepare() {
        std::call_once(ready, [this] { build(); });
    }
    void build() {
        unpacked = uniform();
        dense = direct();
        if (dense)
            return;
        const auto n = keys.size();
        if (n > first.max_size() / 2)
            throw std::length_error("key index too large");
        first.assign(std::bit_ceil(n + n / 2 + 1), unknown);
        for (size_t i = 0; i < n; ++i)
            insert(first[slot(stored_key(i))], i);
    }
    size_t probe(Key key) const {
        if (unpacked != Kind::any) {
            const auto& item = inner(key);
            if (item.kind != unpacked || !item.scalar() || item.form) {
                // A later query box may be unlike its prototype. Keep
                // the structural hash check and its original diagnostic.
                (void)Hash{}(key);
                return unknown;
            }
            key = {&item, 0};
        }
        return locate(key);
    }
    size_t locate(Key key) const {
        if (!dense)
            return first[slot(key)];
        int64_t v;
        if (!small(key, v))
            return unknown;
        auto pos = static_cast<size_t>(v - low);
        return pos < first.size() ? first[pos] : unknown;
    }
    V apply(const V& input) {
        vector_keys(keys);
        like_keys(keys, input);
        const auto kind = member ? Kind::flag : Kind::alternative;
        if (keys.form || input.form)
            return form(kind, input.shape);
        prepare();
        if (input.scalar()) {
            const auto i = probe({&input, 0});
            return member ? flag(i != unknown) : location(i);
        }
        const auto count = input.size();
        if (member) {
            Flags flags(count);
            for (size_t i = 0; i < count; ++i)
                flags[i] = probe({&input, i}) != unknown;
            return stored(Kind::flag, std::move(flags), input.shape);
        }
        auto out = allocate(form(kind), input.shape);
        for (size_t i = 0; i < count; ++i)
            assign(out, i, location(probe({&input, i})));
        return out;
    }
};

// The earliest item with one prior occurrence is the first repeat.
// Keep classifying after it so an invalid later key still fails.
HAP_ENTRY P hp_first_duplicate(P fn, P keys, P, Site site) {
    return result(site, [&] {
        vector_keys(*keys);
        if (keys->form)
            return form(Kind::alternative);
        if (fn) {
            const auto& rules = fn->get<Closure>()->rules;
            if (rules.size() == 1 && rules[0].index && rules[0].index->keys.payload == keys->payload &&
                rules[0].index->keys.kind == keys->kind && rules[0].index->keys.shape == keys->shape) {
                auto& index = *rules[0].index;
                index.prepare();
                return location(index.duplicate);
            }
        }
        size_t distinct = 0, repeated = unknown;
        classify(*keys, [&](size_t i, size_t group) {
            if (group == distinct)
                ++distinct;
            else if (repeated == unknown)
                repeated = i;
            return true;
        });
        return location(repeated);
    });
}

// Tagged search answers have a common .found column exactly when
// every probe succeeds. Keep the original two sites for all fallbacks.
HAP_ENTRY P hp_positions(P keys, P queries, Site lookup, Site projection) {
    if (keys->shape.size() == 1 && !keys->form && !queries->form && keys->kind == queries->kind &&
        column_type(keys->kind) && !queries->scalar() && queries->size()) {
        auto positions = at(lookup, [&]() -> V {
            PreparedIndex index(*keys, false, lookup);
            index.build();
            Numbers values;
            const auto n = queries->size();
            values.reserve(n);
            for (size_t i = 0; i < n; ++i) {
                const auto hit = index.probe({queries, i});
                if (hit == unknown)
                    return {};
                values.emplace_back(Integer::natural(hit));
            }
            return stored(Kind::integer, std::move(values), queries->shape);
        });
        if (positions.payload)
            return keep(std::move(positions));
    }
    auto answer = at(lookup, [&] { return lookup_keys(*keys, *queries); });
    return result(projection, [&] { return field(answer, "found"); });
}

V indexed_lookup(PreparedIndex& index, const V& queries) {
    return at(index.site, [&] {
        try {
            return index.apply(queries);
        } catch (const std::invalid_argument&) {
            if (!index.member && queries.scalar())
                return lookup_keys(index.keys, queries);
            throw;
        }
    });
}
HAP_ENTRY P hp_index_rule(P fn, P keys, uint64_t member, Site site) {
    auto owner = std::make_shared<Callable>(*fn->get<Closure>());
    owner->rules.at(0).index = std::make_shared<PreparedIndex>(*keys, member != 0, site);
    return keep(stored(Kind::verb, std::move(owner)));
}

namespace {
P member(P data, std::string_view name) {
    if (name.empty())
        return data;
    if (data->kind != Kind::record || !data->scalar() || data->form)
        return nullptr;
    const auto& fields = data->get<Fields>();
    const auto it = fields.find(name);
    return it == fields.end() ? nullptr : &it->second;
}
PreparedIndex* projection(P fn) {
    if (!fn->scalar() || fn->kind != Kind::verb || fn->form || arena.depth >= call_depth_limit)
        return nullptr;
    const auto& impl = *fn->get<Closure>();
    if (impl.operation || impl.rules.size() != 1)
        return nullptr;
    const auto& rule = impl.rules.front();
    if (!rule.index || rule.index->member || rule.effect || rule.dyad || rule.rcell || rule.rform ||
        rule.right.kind != Kind::any || rule.right.form)
        return nullptr;
    auto& index = *rule.index;
    return index.keys.form || index.keys.shape.size() != 1 ? nullptr : &index;
}
} // namespace

P indexed_boxes(P fn) {
    auto index = projection(fn);
    return index && index->keys.kind == Kind::box ? &index->keys : nullptr;
}

std::optional<V> indexed_projection(P source, std::string_view fields, size_t pos) {
    const auto dot = fields.find('.');
    auto rows = member(source, fields.substr(0, dot));
    if (!rows || rows->form || rows->shape.size() != 1 || pos >= rows->size())
        return {};
    const auto name = fields.substr(dot + 1);
    V value;
    if (name.empty())
        value = cell(*rows, pos);
    else if (columnar(*rows)) {
        const auto& columns = rows->get<Columns>().values;
        const auto found = columns.find(name);
        if (found == columns.end())
            return {};
        value = cell(found->second, pos);
    } else {
        if (rows->kind != Kind::record)
            return {};
        auto data = member(&rows->get<Cells>()[pos], name);
        if (!data)
            return {};
        value = *data;
    }
    if (value.form)
        return {};
    return value;
}

// The caller retains the full original continuation. A null result
// requests replay, including the original site for every invalid access.
std::optional<size_t> indexed_position(P fn, P query, bool boxed) {
    if (!query->scalar() || (!column_type(query->kind) && !(boxed && query->kind == Kind::record)) ||
        query->form)
        return {};
    auto selected = projection(fn);
    if (!selected || selected->keys.kind != (boxed ? Kind::box : query->kind))
        return {};
    auto& index = *selected;
    try {
        if (query->kind == Kind::record) {
            // A composite key remains boxed. Its full element form,
            // nested axes and equality rules are part of the index.
            const auto key = box(*query);
            like_keys(index.keys, key);
            index.prepare();
            return index.probe({&key, 0});
        }
        index.prepare();
        if (boxed && index.unpacked != query->kind)
            return {};
        return index.locate({query, 0});
    } catch (const std::invalid_argument&) {
        return {};
    }
}
HAP_ENTRY P hp_index_value(P fn, P query, P source, Site plan) {
    auto pos = indexed_position(fn, query, *plan == 'b');
    if (!pos)
        return nullptr;
    try {
        if (*pos == unknown)
            return keep(location(unknown));
        auto value = indexed_projection(source, plan + 1, *pos);
        return value ? keep(tag("found", std::move(*value))) : nullptr;
    } catch (const std::invalid_argument&) {
        return nullptr;
    }
}

// An append-only search can extend its index by the new suffix.
// Hold a strong reference between iterations. A different edit must
// copy on write, so it cannot make a still-matching index stale.
struct GrowingIndex {
    V source;
    Table first;
    size_t indexed = 0;
    bool matches(const V& x) const {
        return source.payload == x.payload && source.kind == x.kind && source.shape == x.shape;
    }
    V lookup(const V& x, const V& y) {
        if (!matches(x)) {
            first.clear();
            indexed = 0;
            source = x;
        }
        try {
            for (; indexed < source.size(); ++indexed)
                first.try_emplace(Key{&source, indexed}, indexed);
            auto it = first.find({&y, 0});
            return location(it == first.end() ? unknown : it->second);
        } catch (const std::invalid_argument&) {
            // Ordered scalar equality can stop before encountering an
            // unhashable nested item. Preserve that order on this path.
            return lookup_keys(x, y);
        }
    }
};

// The caller holds the argument throughout the append and replaces the
// source before returning to Hapanta. The table stores offsets, never
// pointers into the growing element buffer.
V* release_index_prefix(P x) noexcept {
    auto owner = restart_index(x);
    if (!owner || !*owner || !(*owner)->matches(*x))
        return nullptr;
    auto& prefix = (*owner)->source;
    prefix.payload.reset();
    return &prefix;
}

HAP_ENTRY P hp_append_lookup(P x, P y, P, Site site) {
    return result(site, [&] {
        auto slot = restart_index(x);
        if (!slot || x->form || y->form || !y->scalar() || x->size() < 8)
            return lookup_keys(*x, *y);
        vector_keys(*x);
        like_keys(*x, *y);
        if (!*slot)
            *slot = std::make_shared<GrowingIndex>();
        return (*slot)->lookup(*x, *y);
    });
}
} // namespace hap::rt
