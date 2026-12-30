#include "values/space.hpp"
#include "values/equal.hpp"
#include "common/form_info.hpp"
#include "common/names.hpp"
#include "core/seal.hpp"
#include "array/lookup.hpp"

namespace hap::rt::transient {
namespace {
// A scalar record describes a form exactly when every member does.
// Stop on the first concrete member. A DAG of nested fields can
// otherwise revisit a shared child exponentially often.
Word classify(Word x, unsigned depth, unsigned& visits) {
    if (!visits || depth > form_depth_limit)
        return 0;
    --visits;
    if (auto v = handle(x))
        return truth_word(v->form);
    if (primitive_form(x) || object(x, Layout::vector_form))
        return yes;
    if (auto node = node_of(x)) {
        if (node->layout == Layout::fields) {
            auto fields = static_cast<const Field*>(node->data);
            for (size_t i = 0; i < node->size; ++i)
                if (auto result = classify(fields[i].value, depth + 1, visits); result != yes)
                    return result;
            return yes;
        }
        if (node->layout == Layout::box)
            return classify(*static_cast<const Word*>(node->data), depth + 1, visits);
        return node->layout == Layout::text || node->layout == Layout::byte_matrix ||
                       vector_layout(node->layout)
                   ? no
                   : 0;
    }
    return primitive(x) ? no : 0;
}

bool members(Word x, Space& space, std::span<const Field>& out) {
    if (auto node = object(x, Layout::fields)) {
        out = {static_cast<const Field*>(node->data), node->size};
        return true;
    }
    if (scalar(x) == nothing) {
        out = {};
        return true;
    }
    auto v = handle(x);
    if (!v || !v->scalar() || v->kind != Kind::record)
        return false;
    const auto& fields = v->get<Fields>();
    if (fields.size() > 32)
        return false;
    auto first = space.take<Field>(fields.size());
    if (!first)
        return false;
    size_t i = 0;
    for (const auto& [key, value] : fields)
        first[i++] = {key, borrow(&value)};
    out = {first, i};
    return true;
}
} // namespace
Word is_form(Word x) {
    unsigned visits = form_visit_limit;
    return classify(x, 0, visits);
}

namespace {
// A boxed vector can contain different shapes after its first element.
// Check both the witness and every actual cell. Even a match at the
// front cannot hide an invalid key that the full index would reject.
Word compare_fields(const V& box, std::span<const Field> fields, bool witness) {
    if (box.kind != Kind::box || !box.scalar() || box.form != witness || !box.payload)
        return 0;
    const auto& cell = box.get<Cells>().front();
    if (cell.kind != Kind::record || !cell.scalar() || cell.form != witness || !cell.payload)
        return 0;
    const auto& row = cell.get<Fields>();
    if (row.size() != fields.size())
        return 0;
    size_t i = 0;
    bool match = true;
    for (const auto& [key, value] : row) {
        const auto& field = fields[i++];
        if (!value.scalar() || value.form != witness || value.kind == Kind::any || value.kind > Kind::unit ||
            !equal_bytes(key, field.key()) || primitive(field.value) != form_word(value.kind))
            return 0;
        if (!witness && match) {
            auto result = same(field.value, borrow(&value));
            if (!result)
                return 0;
            match = result == yes;
        }
    }
    return truth_word(match);
}
} // namespace

Word indexed_record(P fn, const Node& query, P source, Site plan, Space& space) {
    auto keys = indexed_boxes(fn);
    if (!keys || !keys->payload || !keys->size() || keys->size() > 16 || !query.size || query.size > 8)
        return 0;
    const auto* items = keys->payload->get_if<Cells>();
    std::span fields(static_cast<const Field*>(query.data), query.size);
    if (!items || items->size() != keys->size() || !compare_fields(keys->payload->element(), fields, true))
        return 0;
    auto pos = unknown;
    for (size_t i = 0; i < items->size(); ++i) {
        auto matched = compare_fields((*items)[i], fields, false);
        if (!matched)
            return 0;
        if (matched == yes && pos == unknown)
            pos = i;
    }
    if (pos == unknown)
        return tag_value(space, "absent", nothing);
    if (!source)
        return tag_value(space, "found", number_word(static_cast<int64_t>(pos)));
    auto value = indexed_projection(source, plan, pos);
    return value ? tag_value(space, "found", borrow(keep(std::move(*value)))) : 0;
}

HAP_ENTRY Word hp_local_seal_open(Word key, Word x, Word, Space*) {
    const auto owner = handle(key);
    const auto data = handle(x);
    return owner && data ? borrow(&open_sealed(*owner, *data)) : 0;
}

HAP_ENTRY Word hp_local_replace(Word value, Word replacement, const char* name, Space* space) {
    std::span<const Field> fields;
    if (is_form(replacement) != no || !members(value, *space, fields) || fields.empty() || fields.size() > 32)
        return 0;
    const std::string_view key(name);
    for (size_t i = 0; i < fields.size(); ++i) {
        if (!equal_bytes(fields[i].key(), key))
            continue;
        auto out = space->take<Field>(fields.size());
        if (!out)
            return 0;
        std::copy(fields.begin(), fields.end(), out);
        out[i].value = replacement;
        return row(*space, out, fields.size());
    }
    return 0;
}

// The generated access already carries the exact short spelling.
static Word find_member(const Node& fields, std::string_view key, Word code) {
    auto first = static_cast<const Field*>(fields.data);
    if (!(code & full_name)) {
        for (size_t i = 0; i < fields.size; ++i)
            if (first[i].code == code)
                return first[i].value;
    } else {
        for (size_t i = 0; i < fields.size; ++i)
            if (first[i].code == code && equal_bytes(first[i].key(), key))
                return first[i].value;
    }
    return 0;
}
Word field_value(Word x, std::string_view key) {
    if (auto fields = object(x, Layout::fields))
        return find_member(*fields, key, field_code(key));
    if (auto v = handle(x)) {
        if (v->kind == Kind::record && v->scalar()) {
            const auto& fields = v->get<Fields>();
            auto it = fields.find(key);
            if (it != fields.end())
                return borrow(&it->second);
        }
    }
    return 0;
}
Word row(Space& s, Field* fields, size_t count) {
    return count ? s.put(Layout::fields, fields, count) : nothing;
}
Word tag_value(Space& space, std::string_view key, Word x) {
    if (auto f = space.take<Field>(); f && x) {
        *f = {key, x};
        return row(space, f, 1);
    }
    return 0;
}
namespace {
template <class... Ts> Word make_row(Space& space, const char* names, Ts... args) {
    auto first = space.take<Field>(sizeof...(args));
    if (!first)
        return 0;
    auto f = first;
    for (auto v : {args...})
        *f++ = Field::read(names, v);
    return row(space, first, sizeof...(args));
}

Word insert(Word prefix, std::string_view key, Word value, Space& space) {
    if (!prefix)
        return tag_value(space, key, value);
    auto old = object(prefix, Layout::fields);
    if (!old || old->size >= 32)
        return 0;
    auto fields = space.take<Field>(old->size + 1);
    if (!fields)
        return 0;
    auto first = static_cast<const Field*>(old->data);
    size_t i = 0;
    for (; i < old->size && first[i].key() < key; ++i)
        fields[i] = first[i];
    if (i < old->size && first[i].key() == key)
        return 0;
    fields[i] = {key, value};
    for (; i < old->size; ++i)
        fields[i + 1] = first[i];
    return row(space, fields, old->size + 1);
}

bool name(Word word, std::string_view& out) {
    return text_span(word, out) && names::field(out);
}

// An enumeration has already walked the immutable record. Preserve
// the associated value alongside each valid key. A name from a
// different version still performs a lookup on the requested record.
const Projection* projection(Word name, const Space& space) {
    auto key = object(name, Layout::text);
    return key ? space.linked<Projection>(key->auxiliary) : nullptr;
}

// Every descriptor has a fixed visible prefix. Only the longest
// prefix can append, and only beyond the visible end. Extending an
// earlier version, replacing a key or inserting out of order copies.
struct Extension {
    Field* entries;
    uint32_t used, capacity;
    Word owner;
};
bool tagged(Word x, const char* key) {
    if (auto fields = object(x, Layout::fields))
        return fields->size == 1 && static_cast<const Field*>(fields->data)->key() == key;
    auto v = handle(x);
    return v && v->kind == Kind::record && v->scalar() && v->get<Fields>().size() == 1 &&
           v->get<Fields>().begin()->first == key;
}
// Validate the entire path, including any component after the first miss.
bool probe(Word selector, Word data, Word& found) {
    std::string_view path;
    if (!text_span(selector, path) || path.empty() || path.find('\0') != path.npos)
        return false;
    found = data;
    for (;;) {
        auto dot = path.find('.');
        if (path.empty() || dot == 0)
            return false;
        if (found)
            found = field_value(found, path.substr(0, dot));
        if (dot == path.npos)
            return true;
        path.remove_prefix(dot + 1);
    }
}
} // namespace

Word enclose(Space& space, Word x) {
    auto item = space.take<Word>();
    if (!item || !x)
        return 0;
    *item = x;
    return space.put(Layout::box, item, 1);
}
HAP_ENTRY Word hp_local_box(Word, Word x, Word, Space* space) {
    return enclose(*space, x);
}
HAP_ENTRY Word hp_local_open(Word, Word x, Word, Space*) {
    if (auto node = object(x, Layout::box))
        return *static_cast<const Word*>(node->data);
    if (auto v = handle(x); v && v->kind == Kind::box && v->scalar() && v->payload) {
        const auto& cells = v->get<Cells>();
        if (cells.size() == 1)
            return borrow(&cells.front());
    }
    return 0;
}
HAP_ENTRY Word hp_local_field_count(Word, Word x, Word, Space*) {
    if (auto fields = object(x, Layout::fields))
        return number_word(fields->size);
    if (auto v = handle(x); v && v->scalar() && v->kind == Kind::record) {
        auto count = v->get<Fields>().size();
        return count <= 64 ? number_word(static_cast<int64_t>(count)) : 0;
    }
    return scalar(x) == nothing ? number_word(0) : 0;
}
HAP_ENTRY Word hp_local_field_names(Word, Word x, Word, Space* space) {
    auto from = object(x, Layout::fields);
    auto v = handle(x);
    if (!from && (!v || !v->scalar() || v->kind != Kind::record) && scalar(x) != nothing)
        return 0;
    const auto* fields = v && v->kind == Kind::record ? &v->get<Fields>() : nullptr;
    auto n = from ? from->size : fields ? fields->size() : 0;
    if (n > 64)
        return 0;
    auto keys = space->take<TextItem>(std::max<size_t>(1, n));
    const auto offset = space->cursor;
    auto links = n ? space->take<Projection>(n) : nullptr;
    if (!keys || (n && !links))
        return 0;
    auto member = [&](size_t i, std::string_view key, Word value) {
        if (!keys[i].assign(key))
            return false;
        if (names::field(key)) {
            links[i] = {x, value, static_cast<uint32_t>(i), static_cast<uint32_t>(n)};
            // One-based word offset in this attempt's storage. A view
            // moved across a release point is rebuilt without the link.
            keys[i].node.auxiliary = Space::link(offset + i * sizeof(Projection));
        }
        return true;
    };
    if (from) {
        auto entries = static_cast<const Field*>(from->data);
        for (size_t i = 0; i < n; ++i)
            if (!member(i, entries[i].key(), entries[i].value))
                return 0;
    } else if (fields) {
        size_t i = 0;
        for (const auto& pair : *fields)
            if (!member(i++, pair.first, scalar(borrow(&pair.second))))
                return 0;
    }
    return space->put(Layout::strings, keys, n);
}

namespace {
Word first_member(std::string_view key, Word value, const Projection* entry, Space& space) {
    if (entry && entry->count > 1 && entry->count <= 64 && value) {
        const auto n = entry->count;
        const auto mark = space.cursor;
        auto next = space.take<Extension>();
        auto entries = space.take<Field>(static_cast<size_t>(n));
        if (next && entries) {
            *next = {entries, 1, n, entry->ordinal == 0 ? entry->owner : 0};
            entries[0] = {key, value};
            if (auto x = space.put(Layout::fields, entries, 1, Space::link(mark)))
                return x;
        }
        // An optional reservation must not displace a small row.
        space.cursor = mark;
    }
    return tag_value(space, key, value);
}
} // namespace

HAP_ENTRY Word hp_local_overlay(Word x, Word value, Word field, Space* space) {
    std::string_view key;
    std::span<const Field> first;
    const auto entry = projection(field, *space);
    if (entry)
        key = contents(*node_of(field)); // valid_name was checked during enumeration
    else if (!name(field, key))
        return 0;
    if (!members(x, *space, first) || first.size() >= 64)
        return 0;
    if (first.empty())
        return first_member(key, value, entry, *space);
    if (is_form(value) != no && is_form(x) != no)
        return 0;
    // A consecutive prefix of a single enumeration is already sorted
    // and unique. Appending another key breaks this proof permanently.
    auto source = object(x, Layout::fields);
    auto tail = source ? space->linked<Extension>(source->auxiliary) : nullptr;
    if (tail && tail->entries == first.data() && tail->used == first.size() && tail->used < tail->capacity) {
        const bool next = entry && tail->owner == entry->owner && entry->ordinal == tail->used;
        if (next || first.back().key() < key) {
            if (!next)
                tail->owner = 0;
            tail->entries[tail->used++] = {key, value};
            return space->put(Layout::fields, tail->entries, tail->used, source->auxiliary);
        }
    }
    auto place =
        first.back().key() < key ? first.end() : std::ranges::lower_bound(first, key, {}, &Field::key);
    const bool replacing = place != first.end() && place->key() == key;
    const auto n = first.size() + !replacing;
    auto out = space->take<Field>(n);
    if (!out)
        return 0;
    auto next = std::copy(first.begin(), place, out);
    *next++ = {key, value};
    std::copy(place + replacing, first.end(), next);
    return row(*space, out, n);
}

HAP_ENTRY Word hp_local_union(Word x, Word y, Word, Space* space) {
    std::span<const Field> first, second;
    if (!members(x, *space, first) || !members(y, *space, second))
        return 0;
    if (first.empty())
        return y;
    if (second.empty())
        return x;
    // Two forms describe an alternative. Concrete records use the
    // sorted, right-biased overlay of their members.
    if (first.size() + second.size() > 64 || (is_form(y) != no && is_form(x) != no))
        return 0;
    auto out = space->take<Field>(first.size() + second.size());
    if (!out)
        return 0;
    size_t i = 0, j = 0, n = 0;
    while (i < first.size() && j < second.size()) {
        if (first[i].key() < second[j].key())
            out[n++] = first[i++];
        else {
            if (first[i].key() == second[j].key())
                ++i;
            out[n++] = second[j++];
        }
    }
    while (i < first.size())
        out[n++] = first[i++];
    while (j < second.size())
        out[n++] = second[j++];
    return row(*space, out, n);
}

HAP_ENTRY Word hp_local_fields_1(Word a, Word, const char* name, Space* space) {
    return make_row(*space, name, a);
}
HAP_ENTRY Word hp_local_fields_2(Word a, Word b, const char* names, Space* space) {
    return make_row(*space, names, a, b);
}
HAP_ENTRY Word hp_local_fields_3(Word a, Word b, const char* names, Space* space, Word c) {
    return make_row(*space, names, a, b, c);
}
HAP_ENTRY Word hp_local_fields_4(Word a, Word b, const char* names, Space* space, Word c, Word d) {
    return make_row(*space, names, a, b, c, d);
}
// The descriptor lists stack indices in sorted field order, followed
// by the length-prefixed names. The compiler proved uniqueness.
HAP_ENTRY Word hp_local_fields(const Word* slots, const uint8_t* indices, size_t count, Space* space) {
    auto fields = space->take<Field>(count);
    if (!fields)
        return 0;
    auto keys = reinterpret_cast<const char*>(indices + count);
    for (size_t i = 0; i < count; ++i)
        fields[i] = Field::read(keys, slots[indices[i]]);
    return row(*space, fields, count);
}
HAP_ENTRY Word hp_local_with(Word prefix, Word value, const char* key, Space* space) {
    return insert(prefix, key, value, *space);
}
HAP_ENTRY Word hp_local_record(Word x, Word, Word, Space*) {
    return x ? x : nothing;
}
HAP_ENTRY Word hp_local_field(Word data, Word code, const char* name, Space* space) {
    std::string_view key(name, field_size(code));
    if (auto node = node_of(data)) {
        if (node->layout == Layout::fields)
            return find_member(*node, key, code);
        return node->layout == Layout::rows ? column(*node, key, *space) : 0;
    }
    if (auto x = handle(data);
        x && x->form && !x->scalar() && x->kind == Kind::record && x->get<Fields>().contains(key))
        return borrow(keep(field(*x, std::string(key))));
    if (auto x = handle(data); x && !x->scalar())
        return column(*x, key, *space);
    return field_value(data, key);
}
HAP_ENTRY Word hp_local_named_field(Word prefix, Word value, Word field, Space* space) {
    std::string_view key;
    return name(field, key) ? insert(prefix, key, value, *space) : 0;
}
HAP_ENTRY Word hp_local_dynamic_field(Word data, Word field, Word, Space* space) {
    if (auto entry = projection(field, *space); entry && entry->owner == data)
        return entry->value;
    std::string_view key;
    return name(field, key) ? field_value(data, key) : 0;
}
HAP_ENTRY Word hp_local_tagged(Word data, Word, const char* key, Space*) {
    return truth_word(tagged(data, key));
}
HAP_ENTRY Word hp_local_read_tag(Word data, Word, const char* key, Space*) {
    return tagged(data, key) ? field_value(data, key) : 0;
}
HAP_ENTRY Word hp_local_probe(Word selector, Word data, Word, Space* space) {
    Word found;
    if (!probe(selector, data, found))
        return 0;
    auto fields = space->take<Field>(2);
    if (!fields)
        return 0;
    fields[0] = {"exists", truth_word(found != 0)};
    fields[1] = {"value", found ? found : nothing};
    return row(*space, fields, 2);
}
static Word literal_member(Word data, Word code, const char* name) {
    auto fields = object(data, Layout::fields);
    std::string_view key(name, field_size(code));
    return fields ? find_member(*fields, key, code) : field_value(data, key);
}
// A projected probe may need both answers. Unit is a valid payload,
// so the presence word must remain independent of the stored value.
static Word observed(Word found, Word* payload) {
    *payload = found ? found : nothing;
    return truth_word(found != 0);
}
HAP_ENTRY Word hp_local_field_pair(Word data, Word code, const char* name, Word* payload) {
    return observed(literal_member(data, code, name), payload);
}
HAP_ENTRY Word hp_local_path_pair(Word selector, Word data, Word, Word* payload) {
    Word found;
    if (!probe(selector, data, found))
        return 0;
    return observed(found, payload);
}
HAP_ENTRY Word hp_local_has(Word data, Word code, const char* key, Space*) {
    return truth_word(literal_member(data, code, key) != 0);
}
HAP_ENTRY Word hp_local_optional(Word data, Word code, const char* key, Space*) {
    auto result = literal_member(data, code, key);
    return result ? result : nothing;
}
HAP_ENTRY Word hp_local_probe_exists(Word selector, Word data, Word, Space*) {
    Word found;
    return probe(selector, data, found) ? truth_word(found != 0) : 0;
}
HAP_ENTRY Word hp_local_probe_value(Word selector, Word data, Word, Space*) {
    Word found;
    return probe(selector, data, found) ? (found ? found : nothing) : 0;
}
} // namespace hap::rt::transient
