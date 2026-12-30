#include "array/classify.hpp"
#include "core/fixed.hpp"
#include "core/columns.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace hap::rt {
void vector_keys(const V& x) {
    if (x.shape.size() != 1)
        throw std::invalid_argument("keys must be a vector");
    if (x.kind == Kind::request || x.kind == Kind::verb || x.kind == Kind::opaque)
        throw std::invalid_argument("unordered key form");
}
void like_keys(const V& x, const V& y) {
    if (!identical(element_form(x), element_form(y)))
        throw std::invalid_argument("different key forms");
}
V integers(const std::vector<size_t>& v, const Shape& s) {
    Numbers out;
    out.reserve(v.size());
    for (size_t i : v)
        out.emplace_back(Integer::natural(i));
    return stored(Kind::integer, std::move(out), s);
}

namespace {
template <class T> auto bits(T x) {
    using U = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
    return std::isnan(x) ? std::numeric_limits<U>::max() : std::bit_cast<U>(x);
}
} // namespace
bool Key::operator==(const Key& k) const {
    if (input->kind != k.input->kind)
        return false;
    switch (input->kind) {
    case Kind::f32:
        return bits(input->get<Singles>()[i]) == bits(k.input->get<Singles>()[k.i]);
    case Kind::f64:
        return bits(input->get<Doubles>()[i]) == bits(k.input->get<Doubles>()[k.i]);
    case Kind::i32:
        return input->get<Ints>()[i] == k.input->get<Ints>()[k.i];
    case Kind::flag:
        return input->get<Flags>()[i] == k.input->get<Flags>()[k.i];
    case Kind::text:
        return input->get<Strings>()[i] == k.input->get<Strings>()[k.i];
    case Kind::character:
        return input->get<Characters>()[i] == k.input->get<Characters>()[k.i];
    default:
        if (fixed(input->kind))
            return with_fixed(input->kind, [&]<class T> {
                return input->get<std::vector<T>>()[i] == k.input->get<std::vector<T>>()[k.i];
            });
        if (exact(input->kind))
            return input->get<Numbers>()[i] == k.input->get<Numbers>()[k.i];
        return identical(cell(*input, i), cell(*k.input, k.i));
    }
}
size_t Hash::operator()(const Key& k) const {
    const auto& x = *k.input;
    switch (x.kind) {
    case Kind::f32:
        return std::hash<uint32_t>{}(bits(x.get<Singles>()[k.i]));
    case Kind::f64:
        return std::hash<uint64_t>{}(bits(x.get<Doubles>()[k.i]));
    case Kind::i32:
        return std::hash<int32_t>{}(x.get<Ints>()[k.i]);
    case Kind::flag:
        return x.get<Flags>()[k.i];
    case Kind::text:
        return std::hash<std::string>{}(x.get<Strings>()[k.i]);
    case Kind::character:
        return std::hash<uint32_t>{}(x.get<Characters>()[k.i]);
    default:
        if (fixed(x.kind))
            return with_fixed(x.kind, [&]<class T> { return std::hash<T>{}(x.get<std::vector<T>>()[k.i]); });
        if (exact(x.kind)) {
            const auto& value = x.get<Numbers>()[k.i];
            return value.n.hash() * 16777619u + value.d.hash();
        }
        if (x.kind == Kind::unit)
            return static_cast<size_t>(Kind::unit);
        if (x.kind == Kind::record || x.kind == Kind::box || x.kind == Kind::alternative)
            return structural_hash(cell(x, k.i));
        throw std::invalid_argument("unsupported collection key");
    }
}
// The same equality and hashing apply to arrays, grouped rows and
// persistent indexes. Columnar and row-major records must agree.
size_t structural_hash(const V& key) {
    if (key.form || key.kind == Kind::opaque || key.kind == Kind::verb || key.kind == Kind::request ||
        key.kind == Kind::view || key.kind == Kind::range)
        throw std::invalid_argument("unsupported collection key");
    auto hash = static_cast<size_t>(key.kind);
    auto mix = [&](size_t n) { hash = (hash ^ n) * 1099511628211ull; };
    for (const auto& axis : key.shape) {
        mix(axis.length);
        if (!axis.name.empty())
            mix(std::hash<std::string>{}(axis.name));
    }
    if (key.kind == Kind::unit || !key.size())
        return hash;
    if (columnar(key)) {
        for (size_t i = 0; i < key.size(); ++i)
            mix(structural_hash(cell(key, i)));
    } else if (key.payload->get_if<Fields>()) {
        for (const auto& [name, item] : key.get<Fields>()) {
            mix(std::hash<std::string>{}(name));
            mix(structural_hash(item));
        }
    } else if (key.payload->get_if<Cells>()) {
        for (const auto& item : key.get<Cells>())
            mix(structural_hash(item));
    } else {
        for (size_t i = 0; i < key.size(); ++i)
            mix(Hash{}({&key, i}));
    }
    return hash;
}
Groups::Groups(const V& x, Detail detail) : keys(x) {
    vector_keys(keys);
    if (keys.form)
        return;
    if (detail != Detail::labels)
        id.reserve(x.size());
    if (detail == Detail::full)
        ordinal.reserve(x.size());
    classify(keys, [&](size_t i, size_t group) {
        if (group == first.size())
            first.push_back(i);
        if (detail == Detail::labels)
            return true;
        if (group == counts.size())
            counts.push_back(0);
        id.push_back(group);
        if (detail == Detail::full)
            ordinal.push_back(counts[group]);
        ++counts[group];
        return true;
    });
}
std::vector<std::vector<size_t>> Groups::partition() const {
    std::vector<std::vector<size_t>> rows(first.size());
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i].reserve(counts[i]);
    for (size_t i = 0; i < id.size(); ++i)
        rows[id[i]].push_back(i);
    return rows;
}

namespace {
std::shared_ptr<Groups> classification(P plan, const V& keys, Groups::Detail detail = Groups::Detail::rows) {
    if (!plan)
        return std::make_shared<Groups>(keys, detail);
    return std::static_pointer_cast<Groups>(plan->get<Resource>());
}

V groups(const Groups& g, P values) {
    if (values && values->shape != g.keys.shape)
        throw std::invalid_argument("key and value axes differ");
    const auto order = vector_shape(g.first.size());
    auto proto = values ? element_form(*values) : form(Kind::integer);
    proto.shape = vector_shape(unknown);
    auto boxed = box(proto);
    if (g.keys.form || (values && values->form)) {
        boxed.shape = vector_shape(unknown);
        return boxed;
    }
    auto out = allocate(boxed, order);
    const auto rows = g.partition();
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto shape = vector_shape(rows[i].size());
        auto cell = values ? select_cells(*values, shape, rows[i]) : integers(rows[i], shape);
        assign(out, i, box(std::move(cell)));
    }
    return out;
}
V grouped_with(const V& f, const Groups& g, const V& data, Site site) {
    if (data.shape != g.keys.shape)
        throw std::invalid_argument("key and value axes differ");
    const bool query = data.form || g.keys.form;
    if (query || g.first.empty()) {
        auto t = element_form(data);
        t.shape = vector_shape(unknown);
        auto answer = describe_value(invoke(f, nullptr, &t, site));
        if (query) {
            answer.shape = append(vector_shape(unknown), answer.shape);
            return answer;
        }
        return assemble({}, vector_shape(0), answer);
    }
    const auto rows = g.partition();
    Cells items;
    items.reserve(rows.size());
    for (const auto& positions : rows) {
        Scope scope;
        if (arena.current_index == unknown)
            arena.current_index = items.size();
        auto values = select_cells(data, vector_shape(positions.size()), positions);
        items.push_back(invoke(f, nullptr, &values, site));
    }
    return assemble(items, vector_shape(rows.size()));
}

} // namespace

V grouped(const V& f, const V& keys, const V& data, Site site) {
    return grouped_with(f, Groups(keys, Groups::Detail::rows), data, site);
}
HAP_ENTRY P hp_key_plan(P keys, P, P, Site s) {
    return result(s, [&] { return stored(Kind::opaque, Resource(std::make_shared<Groups>(*keys))); });
}
HAP_ENTRY P hp_key_labels(P keys, P, P, Site s) {
    return result(s, [&] {
        return stored(Kind::opaque, Resource(std::make_shared<Groups>(*keys, Groups::Detail::labels)));
    });
}
HAP_ENTRY P hp_key_rows(P keys, P, P, Site s) {
    return result(s, [&] {
        return stored(Kind::opaque, Resource(std::make_shared<Groups>(*keys, Groups::Detail::rows)));
    });
}
HAP_ENTRY P hp_unique(P plan, P x, P, Site s) {
    return result(s, [&] {
        auto g = classification(plan, *x, Groups::Detail::labels);
        auto shape = x->shape;
        shape[0].length = x->form ? unknown : g->first.size();
        return select_cells(*x, shape, g->first);
    });
}
HAP_ENTRY P hp_firsts(P plan, P x, P, Site s) {
    return result(s, [&] {
        auto g = classification(plan, *x, Groups::Detail::labels);
        if (x->form)
            return form(Kind::flag, x->shape);
        Flags mask(x->size(), 0);
        for (auto i : g->first)
            mask[i] = 1;
        return stored(Kind::flag, std::move(mask), x->shape);
    });
}
HAP_ENTRY P hp_classify(P plan, P x, P, Site s) {
    return result(s, [&] {
        auto g = classification(plan, *x);
        return x->form ? form(Kind::integer, x->shape) : integers(g->id, x->shape);
    });
}
HAP_ENTRY P hp_occurrences(P plan, P x, P, Site s) {
    return result(s, [&] {
        auto g = classification(plan, *x, Groups::Detail::full);
        return x->form ? form(Kind::integer, x->shape) : integers(g->ordinal, x->shape);
    });
}
HAP_ENTRY P hp_groups(P plan, P x, P, Site s) {
    return result(s, [&] { return groups(*classification(plan, *x), nullptr); });
}
HAP_ENTRY P hp_group_values(P x, P y, P plan, Site s) {
    return result(s, [&] { return groups(*classification(plan, *x), y); });
}
HAP_ENTRY P hp_by_key(P keys, P values, P f, Site s) {
    return result(s, [&] { return grouped(*f, *keys, *values, s); });
}
HAP_ENTRY P hp_by_plan(P plan, P values, P f, Site s) {
    return result(s, [&] {
        return grouped_with(*f, *std::static_pointer_cast<Groups>(plan->get<Resource>()), *values, s);
    });
}
} // namespace hap::rt
