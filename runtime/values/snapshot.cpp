#include "values/snapshot.hpp"
#include "values/port.hpp"
#include "core/shared.hpp"

#include <array>
#include <cstring>

namespace hap::rt::transient {
namespace {
bool immediate(Word x) {
    auto tag = x & mask;
    return x == no || x == yes || x == nothing || tag == number_tag || tag == byte_tag || tag == index_tag ||
           tag == fixed_tag;
}
// The value is already pinned for the duration of this attempt. Project
// only positional byte vectors and scalar text. Labelled or shaped
// values keep the original handle and all of their metadata.
Word project(Space& space, P pinned) {
    auto x = borrow(pinned);
    std::string_view view;
    if (pinned->kind == Kind::u8 && byte_span(x, view))
        return space.span(Layout::bytes, view);
    if (pinned->kind == Kind::text && text_span(x, view))
        return space.span(Layout::text, view);
    return scalar(x);
}
std::string_view backing(const V& value) {
    return value.kind == Kind::text ? std::string_view(string(value)) : byte_view(value);
}
} // namespace

V Snapshot::Member::owned() const {
    if (immediate)
        return materialize(immediate);
    if (!window.length)
        return value;
    auto part = backing(value).substr(window.first, window.length);
    return value.kind == Kind::text ? text(std::string(part)) : byte_vector(part);
}

Word Snapshot::Member::lend(Space& space) const {
    if (immediate)
        return immediate;
    auto pin = keep(value);
    if (!window.length)
        return project(space, pin);
    auto part = backing(*pin).substr(window.first, window.length);
    return space.span(value.kind == Kind::text ? Layout::text : Layout::bytes, part);
}

bool Snapshot::Member::narrow(Word prior, Word next, Window& result) const {
    auto from = node_of(prior), to = node_of(next);
    if (!from || !to || from->layout != to->layout || !to->size ||
        (to->layout != Layout::bytes && to->layout != Layout::text) || to->size > from->size)
        return false;
    auto source = contents(*from);
    const auto delta = reinterpret_cast<Word>(contents(*to).data()) - reinterpret_cast<Word>(source.data());
    // Each prior span was pinned by lend(). Limit retention to twice
    // the visible bytes. Consecutive drops then copy a geometric series.
    if (delta > source.size() - to->size || 2ull * to->size < backing(value).size())
        return false;
    result = {window.first + static_cast<uint32_t>(delta), to->size};
    return true;
}

const V& Snapshot::owned() {
    if (scalar) {
        durable = materialize(scalar);
        scalar = 0;
    } else if (!fields.empty()) {
        Fields data;
        for (const auto& member : fields)
            data.emplace_hint(data.end(), member.name, member.owned());
        durable = record(std::move(data));
        fields.clear();
    }
    return durable;
}

Word Snapshot::lend(Space& space) const {
    if (scalar)
        return scalar;
    if (fields.empty()) {
        auto pin = keep(durable);
        if (pin->kind != Kind::record || !pin->scalar() || pin->form)
            return borrow(pin);
        const auto& entries = pin->get<Fields>();
        if (entries.empty() || entries.size() > field_limit)
            return borrow(pin);
        const auto mark = space.cursor;
        auto first = space.take<Field>(entries.size());
        if (!first)
            return borrow(pin);
        size_t i = 0;
        for (const auto& [key, item] : entries) {
            if (item.kind > Kind::unit)
                break;
            auto value = project(space, &item);
            if (!value)
                break;
            first[i++] = {key, value};
        }
        if (i == entries.size())
            if (auto result = row(space, first, i))
                return result;
        space.cursor = mark;
        return borrow(pin);
    }
    // The slot may be replaced before a later instruction reads the
    // old reply. Pin the handles and copy even dynamic field names.
    auto data = space.take<Field>(fields.size());
    if (!data)
        return 0;
    auto out = data;
    for (const auto& member : fields) {
        auto value = member.lend(space);
        if (!value)
            return 0;
        *out = {member.name, value};
        if (out->code & full_name) {
            auto name = space.take<char>(member.name.size());
            if (!name)
                return 0;
            std::memcpy(name, member.name.data(), member.name.size());
            out->name = name;
        } else
            out->name = reinterpret_cast<const char*>(&out->code);
        ++out;
    }
    return row(space, data, fields.size());
}

void Snapshot::replace(V value) {
    if (!publication_data(value))
        throw std::invalid_argument("a stateful verb can retain only immutable data");
    durable = std::move(value);
    fields.clear();
    scalar = 0;
}

// The generated step often returns the same buffer or label with a
// new scalar cursor. An unchanged field word refers to the very value
// lent by this slot. Compare identities only, never the buffer bytes.
bool Snapshot::reuse(const Node& next, Word prior) {
    if (fields.size() != next.size)
        return false;
    auto old = object(prior, Layout::fields);
    if (!old || old->size != next.size)
        return false;
    std::array<Window, field_limit> changed{};
    auto a = static_cast<const Field*>(old->data);
    auto b = static_cast<const Field*>(next.data);
    for (size_t i = 0; i < fields.size(); ++i) {
        if (a[i].code != b[i].code || ((a[i].code & full_name) && a[i].key() != b[i].key()))
            return false;
        if (a[i].value == b[i].value || (fields[i].immediate && immediate(b[i].value)))
            continue;
        if (!fields[i].narrow(a[i].value, b[i].value, changed[i]))
            return false;
    }
    // Validate the entire update before touching even the first field.
    for (size_t i = 0; i < fields.size(); ++i) {
        if (fields[i].immediate)
            fields[i].immediate = b[i].value;
        else if (changed[i].length)
            fields[i].window = changed[i];
    }
    return true;
}

void Snapshot::replace(Word value, Word prior) {
    if (value == prior)
        return;
    if (immediate(value)) {
        scalar = value;
        durable = V{};
        fields.clear();
        return;
    }
    auto node = object(value, Layout::fields);
    if (!node || !node->size || node->size > field_limit)
        return replace(materialize(value));
    if (reuse(*node, prior))
        return;
    // Prepare everything before committing. Handle-backed fields use
    // the same publication check as the ordinary transition. Nested
    // temporary graphs require the complete publication path.
    std::vector<Member> next;
    next.reserve(node->size);
    // A changed label or a buffer below the retention threshold
    // should not force another, independent span to be copied.
    auto old = fields.empty() ? nullptr : object(prior, Layout::fields);
    auto previous = old && old->size == fields.size() ? static_cast<const Field*>(old->data) : nullptr;
    for (auto& field : std::span(static_cast<const Field*>(node->data), node->size)) {
        auto x = field.value;
        if (immediate(x))
            next.push_back({std::string(field.key()), x, {}});
        else if (object(x, Layout::bytes) || object(x, Layout::text)) {
            const auto i = next.size();
            if (previous && i < fields.size() && fields[i].name == field.key()) {
                auto source = previous[i].value;
                auto part = fields[i].window;
                if (source == x || fields[i].narrow(source, x, part)) {
                    next.push_back(fields[i]);
                    next.back().window = part;
                    continue;
                }
            }
            // Own only this span. A complete record, including the
            // surrounding scalar fields, need never leave the region.
            auto owned = materialize(x);
            if (!publication_data(owned))
                return replace(materialize(value));
            next.push_back({std::string(field.key()), 0, std::move(owned)});
        } else {
            auto v = handle(x);
            if (!v || v->kind < Kind::integer || v->kind > Kind::unit || !publication_data(*v))
                return replace(materialize(value));
            next.push_back({std::string(field.key()), 0, *v});
        }
    }
    fields = std::move(next);
    durable = V{};
    scalar = 0;
}
} // namespace hap::rt::transient
