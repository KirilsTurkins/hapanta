#include "values/search.hpp"
#include "values/fragment.hpp"
#include "values/integers.hpp"
#include "values/equal.hpp"
#include "core/slice.hpp"
#include "common/byte_window.hpp"
#include "common/join_query.hpp"
#include "array/pattern.hpp"
#include "array/array.hpp"
#include "values/utf8.hpp"

#include <cstring>

namespace hap::rt {
HAP_ENTRY P hp_join(P, P, P, Site);
}
namespace hap::rt::transient {
bool text_span(Word x, std::string_view& out) {
    if (auto node = object(x, Layout::text)) {
        out = contents(*node);
        return true;
    }
    if (auto v = handle(x); v && v->kind == Kind::text && v->scalar() && !v->form) {
        out = string(*v);
        return true;
    }
    return false;
}
bool byte_span(Word x, std::string_view& out) {
    if (auto node = object(x, Layout::bytes)) {
        out = contents(*node);
        return true;
    }
    if (auto v = handle(x); v && v->kind == Kind::u8 && v->shape.size() == 1 && !v->form &&
                            !named(v->shape) && v->shape.front().variable.empty()) {
        auto bytes = elements<uint8_t>(*v);
        out = bytes.empty() ? std::string_view{}
                            : std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        return true;
    }
    return false;
}
bool strings_span(Word x, Space& space, std::span<const TextItem>& out) {
    if (auto node = object(x, Layout::strings)) {
        out = {static_cast<const TextItem*>(node->data), node->size};
        return true;
    }
    auto v = handle(x);
    if (!v || v->kind != Kind::text || v->form || v->shape.size() != 1 || named(v->shape) ||
        !v->shape.front().variable.empty())
        return false;
    auto& strings = v->get<Strings>();
    auto data = space.take<TextItem>(std::max<size_t>(1, strings.size()));
    if (!data)
        return false;
    for (size_t i = 0; i < strings.size(); ++i)
        if (!data[i].assign(strings[i]))
            return false;
    out = {data, strings.size()};
    return true;
}

Word text_equal(Word x, Word y, Space& space, bool equal) {
    std::string_view key;
    std::span<const TextItem> values;
    if (!(text_span(y, key) && strings_span(x, space, values)) &&
        !(text_span(x, key) && strings_span(y, space, values)))
        return 0;
    auto flags = space.take<uint8_t>(std::max<size_t>(1, values.size()));
    if (!flags)
        return 0;
    for (size_t i = 0; i < values.size(); ++i)
        flags[i] = equal_bytes(values[i], key) == equal;
    return space.put(Layout::flags, flags, values.size());
}
bool flags_span(Word x, std::string_view& out) {
    if (auto flags = object(x, Layout::flags)) {
        out = contents(*flags);
        return true;
    }
    if (auto v = handle(x); v && v->kind == Kind::flag && !v->form && v->shape.size() == 1 &&
                            !named(v->shape) && v->shape.front().variable.empty()) {
        auto values = elements<uint8_t>(*v);
        out = values.empty() ? std::string_view{}
                             : std::string_view(reinterpret_cast<const char*>(values.data()), values.size());
        return true;
    }
    return false;
}
namespace {
Word fragment(Word n, Word x, Space& space, bool take) {
    int64_t count;
    if (!number(n, count))
        return 0;
    // Keep positional vectors in their original representation. A
    // slice owns no storage and never inherits an allocation hint.
    if (const auto node = node_of(x);
        node && (node->layout == Layout::positions || node->layout == Layout::indices ||
                 node->layout == Layout::integers || node->layout == Layout::flags)) {
        Fragment slice{0, node->size};
        if (!slice.shorten(count, take))
            return 0;
        const auto [start, width] = slice;
        if (node->layout == Layout::flags)
            return space.span(Layout::flags, contents(*node).substr(start, width));
        const auto offset = width ? start : 0;
        if (node->layout == Layout::integers)
            return space.put(node->layout, static_cast<const Word*>(node->data) + offset, width);
        return space.put(node->layout, static_cast<const uint32_t*>(node->data) + offset, width);
    }
    std::string_view bytes;
    std::span<const TextItem> strings;
    const auto rows = object(x, Layout::rows);
    const auto list = box_vector(x, space);
    const bool binary = byte_span(x, bytes);
    if (!binary && !rows && !list && !strings_span(x, space, strings))
        return 0;
    Fragment slice{0, binary ? bytes.size() : rows ? rows->size : list ? list->size : strings.size()};
    if (!slice.shorten(count, take))
        return 0;
    const auto [start, width] = slice;
    if (binary)
        return space.span(Layout::bytes, bytes.substr(start, width));
    if (rows)
        return space.put(Layout::rows, static_cast<const Word*>(rows->data) + (width ? start : 0), width);
    if (list)
        return boxed(space, boxes(*list).items + start, width, boxes(*list).witness);
    return space.put(Layout::strings, strings.data() + start, width);
}
} // namespace

HAP_ENTRY Word hp_local_literal(const char* x, size_t n, Word binary, Space* space) {
    return space->span(binary ? Layout::bytes : Layout::text, {x, n});
}
HAP_ENTRY Word hp_local_join(Word a, Word b, Word, Space* space, Site site) {
    if (object(b, Layout::rows))
        return append_rows(a, b, *space);
    if (auto right = object(b, Layout::boxes))
        return append_boxes(a, *right, *space);
    if (auto x = handle(a); x && x->kind == Kind::record && !x->form && x->shape.size() == 1)
        if (auto y = handle(b); y && y->kind == Kind::record && !y->form && y->shape.size() == 1)
            return borrow(hp_join(x, y, nullptr, site));
    std::string_view first, second;
    auto layout = Layout::text;
    if (!text_span(a, first) || !text_span(b, second)) {
        layout = Layout::bytes;
        if (!byte_span(a, first) || !byte_span(b, second))
            return 0;
    }
    if (first.empty())
        return b;
    if (second.empty())
        return a;
    if (first.size() > Space::span_limit || second.size() > Space::span_limit)
        return 0;
    const size_t n = first.size() + second.size();
    auto data = space->take<char>(n);
    if (!data)
        return 0;
    std::memcpy(data, first.data(), first.size());
    std::memcpy(data + first.size(), second.data(), second.size());
    return space->put(layout, data, n);
}
namespace {
// Measure and validate all inputs before taking any space. For a byte
// join the compiler recorded which operands were converted from text.
// Never decode a raw byte part or accept bytes for a required text part.
template <bool encoded> Word spans(const Word* slots, const uint8_t* indices, size_t count, Space* space) {
    std::string_view parts[join_slots];
    if (!count || count > std::size(parts))
        return 0;
    const bool text = !encoded && text_span(slots[indices[0]], parts[0]);
    size_t size = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto word = slots[indices[i]];
        if constexpr (encoded) {
            const auto source = static_cast<SpanSource>(indices[count + i]);
            if (source == SpanSource::text) {
                if (!text_span(word, parts[i]))
                    return 0;
            } else if (source != SpanSource::bytes || !byte_span(word, parts[i]))
                return 0;
        } else if (text ? i && !text_span(word, parts[i]) : !byte_span(word, parts[i]))
            return 0;
        if (parts[i].size() > Space::span_limit - size)
            return 0;
        size += parts[i].size();
    }
    auto data = space->take<char>(std::max<size_t>(1, size));
    if (!data)
        return 0;
    auto output = data;
    for (size_t i = 0; i < count; ++i)
        if (!parts[i].empty()) {
            std::memcpy(output, parts[i].data(), parts[i].size());
            output += parts[i].size();
        }
    return space->put(text ? Layout::text : Layout::bytes, data, size);
}
} // namespace

HAP_ENTRY Word hp_local_spans(const Word* slots, const uint8_t* indices, size_t count, Space* space) {
    return spans<false>(slots, indices, count, space);
}
HAP_ENTRY Word hp_local_encoded_spans(const Word* slots, const uint8_t* indices, size_t count,
                                       Space* space) {
    return spans<true>(slots, indices, count, space);
}

namespace {
// The lengths have already been checked. The partition boundaries
// need not agree and a zero-width part on either side is harmless.
bool same_parts(const std::string_view* parts, size_t split, size_t size) {
    std::string_view a, b;
    size_t i = 0, j = split;
    while (size) {
        while (a.empty())
            a = parts[i++];
        while (b.empty())
            b = parts[j++];
        const auto n = std::min(a.size(), b.size());
        if (!equal_bytes(a.substr(0, n), b.substr(0, n)))
            return false;
        a.remove_prefix(n);
        b.remove_prefix(n);
        size -= n;
    }
    return true;
}
} // namespace

// Observe a concatenation without creating its bytes. Validate all
// operands before deciding equality, even if the first byte differs.
HAP_ENTRY Word hp_local_join_query(const Word* slots, const uint8_t* indices, size_t count, Space*) {
    if (count < 2 || count > join_slots)
        return 0;
    const auto query = static_cast<JoinQuery>(indices[count]);
    const size_t split = indices[count + 1];
    if (!split || split > count)
        return 0;
    std::string_view parts[join_slots];
    const bool text = text_span(slots[indices[0]], parts[0]);
    size_t a = 0, b = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto value = slots[indices[i]];
        if (text ? (i && !text_span(value, parts[i])) : !byte_span(value, parts[i]))
            return 0;
        auto& length = i < split ? a : b;
        if (parts[i].size() > UINT32_MAX - length)
            return 0;
        length += parts[i].size();
    }
    switch (query) {
    case JoinQuery::count:
        return number_word(text ? 1 : static_cast<int64_t>(a));
    case JoinQuery::utf8:
        return text ? number_word(static_cast<int64_t>(a)) : 0;
    case JoinQuery::empty:
    case JoinQuery::nonempty:
        return truth_word((text || a) == (query == JoinQuery::nonempty));
    case JoinQuery::equal:
    case JoinQuery::unequal:
        // Elementwise equality on byte vectors returns a vector.
        if (!text)
            return 0;
        [[fallthrough]];
    case JoinQuery::same:
    case JoinQuery::different:
        if (split == count)
            return 0;
        return truth_word((a == b && same_parts(parts, split, a)) ==
                          (query == JoinQuery::same || query == JoinQuery::equal));
    default:
        return 0;
    }
}

HAP_ENTRY Word hp_local_utf8_length(Word, Word x, Word, Space*) {
    std::string_view s;
    return text_span(x, s) && s.size() <= UINT32_MAX ? number_word(static_cast<int64_t>(s.size())) : 0;
}
HAP_ENTRY Word hp_local_pack_bytes(Word, Word x, Word, Space* space) {
    std::string_view s;
    return text_span(x, s) ? space->span(Layout::bytes, s) : 0;
}
// The binary layout pass can already have combined a pack and
// decode. A scalar text value has exactly one UTF-8 representation.
HAP_ENTRY Word hp_local_roundtrip(Word target, Word x, Word, Space*) {
    const auto text = form_word(Kind::text);
    return scalar(target) == text && primitive(x) == text ? x : 0;
}
HAP_ENTRY Word hp_local_decode(Word target, Word x, Utf8Prefix prefix, Space* space) {
    std::string_view s;
    if (scalar(target) != form_word(Kind::text) || !byte_span(x, s) || invalid_offset(s, prefix) != s.npos)
        return 0;
    return space->span(Layout::text, s);
}
HAP_ENTRY Word hp_local_utf8(Word, Word x, const char* tags, Space* space, Utf8Prefix prefix) {
    std::string_view s;
    if (!byte_span(x, s))
        return 0;
    auto bad = invalid_offset(s, prefix);
    if (bad != s.npos)
        return tag_value(*space, tags + std::strlen(tags) + 1, number_word(static_cast<int64_t>(bad)));
    return tag_value(*space, tags, space->span(Layout::text, s));
}
HAP_ENTRY Word hp_local_utf8_test(Word, Word x, Word valid, Space*, Utf8Prefix prefix) {
    std::string_view s;
    return byte_span(x, s) ? truth_word((invalid_offset(s, prefix) == s.npos) == bool(valid)) : 0;
}
// Owned inputs can compare the same bytes without an intermediate
// slice. A short exact take still needs the original bounds fault.
HAP_ENTRY Word hp_local_match_bytes(Word x, Word y, Word code, Space*) {
    auto match = ByteMatch::read(code);
    std::string_view input, key;
    if (!(match.text ? text_span(x, input) : byte_span(x, input)) || !byte_span(y, key) || key.empty() ||
        (!match.clamped && key.size() > input.size()))
        return 0;
    const bool equal = match.suffix ? input.ends_with(key) : input.starts_with(key);
    return truth_word(equal != match.different);
}

HAP_ENTRY Word hp_local_take(Word n, Word x, Word, Space* space) {
    return fragment(n, x, *space, true);
}
HAP_ENTRY Word hp_local_drop(Word n, Word x, Word, Space* space) {
    return fragment(n, x, *space, false);
}

// Keep the encounter order and return positions as exact integers.
// The comparison need not allocate an intermediate Boolean vector.
HAP_ENTRY Word hp_local_matching_positions(Word x, Word y, Word unequal, Space* space) {
    auto gather = [&](size_t n, auto equal) -> Word {
        auto indices = space->take<uint32_t>(std::max<size_t>(1, n));
        if (!indices)
            return 0;
        size_t used = 0;
        for (size_t i = 0; i < n; ++i)
            if (equal(i) != bool(unequal))
                indices[used++] = static_cast<uint32_t>(i);
        return space->put(Layout::positions, indices, used);
    };
    std::string_view key;
    std::span<const TextItem> values;
    if ((text_span(y, key) && strings_span(x, *space, values)) ||
        (text_span(x, key) && strings_span(y, *space, values)))
        return gather(values.size(), [&](size_t i) { return equal_bytes(values[i], key); });
    auto v = scalar(y);
    if ((v & mask) != number_tag) {
        v = scalar(x);
        x = y;
    }
    if ((v & mask) != number_tag)
        return 0;
    auto data = small_integers(x, *space);
    if (!data.data())
        return 0;
    return gather(data.size(), [&](size_t i) { return data[i] == v; });
}

namespace {
template <bool reverse = false> Word position(Word x, Word query) {
    std::string_view s;
    auto needle = scalar(query);
    char value;
    if ((needle & mask) == byte_tag && byte_span(x, s))
        value = static_cast<char>(needle >> 3);
    else if ((needle == yes || needle == no) && flags_span(x, s))
        value = needle == yes;
    else
        return 0;
    const auto pos = reverse ? s.rfind(value) : s.find(value);
    if (pos == s.npos)
        return no_offset;
    return number_word(static_cast<int64_t>(reverse ? s.size() - 1 - pos : pos));
}
Word pattern_position(Word pattern, Word data) {
    std::string_view word, bytes;
    if (!byte_span(pattern, word) || word.empty() || !byte_span(data, bytes))
        return 0;
    size_t first = unknown;
    patterns::byte_matches<true>(word, bytes, true, [&](size_t offset) { first = offset; });
    return first == unknown ? no_offset : number_word(static_cast<int64_t>(first));
}
} // namespace
HAP_ENTRY Word hp_local_pattern_first(Word pattern, Word data, Word, Space* space) {
    return search_result(*space, pattern_position(pattern, data));
}
HAP_ENTRY Word hp_local_find_pattern(Word pattern, Word data, Word, Space*) {
    return pattern_position(pattern, data);
}
HAP_ENTRY Word hp_local_lookup(Word x, Word query, Word, Space* space) {
    return search_result(*space, position(x, query));
}
HAP_ENTRY Word hp_local_find(Word x, Word query, Word, Space*) {
    return position(x, query);
}
HAP_ENTRY Word hp_local_positions(Word x, Word query, Word, Space*) {
    return required_offset(position(x, query));
}
HAP_ENTRY Word hp_local_reverse_lookup(Word x, Word query, Word, Space* space) {
    return search_result(*space, position<true>(x, query));
}
HAP_ENTRY Word hp_local_find_reverse(Word x, Word query, Word, Space*) {
    return position<true>(x, query);
}
HAP_ENTRY Word hp_local_reverse_position(Word x, Word query, Word, Space*) {
    return required_offset(position<true>(x, query));
}
HAP_ENTRY Word hp_local_reverse(Word, Word x, Word, Space* space) {
    std::string_view data;
    auto flags = flags_span(x, data);
    if (!flags && !byte_span(x, data))
        return 0;
    if (data.size() < 2)
        return x;
    auto dst = space->take<char>(data.size());
    if (!dst)
        return 0;
    std::reverse_copy(data.begin(), data.end(), dst);
    return space->put(flags ? Layout::flags : Layout::bytes, dst, data.size());
}
HAP_ENTRY Word hp_local_unique(Word plan, Word x, Word, Space* space) {
    std::span<const TextItem> words;
    if (plan || !strings_span(x, *space, words) || words.size() > 64)
        return 0;
    auto values = space->take<TextItem>(std::max<size_t>(words.size(), 1));
    if (!values)
        return 0;
    size_t n = 0;
    for (auto s : words)
        if (std::find(values, values + n, s) == values + n)
            values[n++] = s;
    return space->put(Layout::strings, values, n);
}
HAP_ENTRY Word hp_local_text_join(Word, Word sep, Word data, Space* space) {
    std::string_view glue;
    std::span<const TextItem> words;
    if (!text_span(sep, glue) || !strings_span(data, *space, words) || words.empty())
        return 0;
    size_t size = 0;
    for (size_t i = 0; i < words.size(); ++i) {
        if (i) {
            if (glue.size() > Space::span_limit - size)
                return 0;
            size += glue.size();
        }
        auto count = words[i].node.size;
        if (count > Space::span_limit - size)
            return 0;
        size += count;
    }
    auto out = space->take<char>(std::max<size_t>(size, 1));
    if (!out)
        return 0;
    auto write = out;
    for (size_t i = 0; i < words.size(); ++i) {
        if (i)
            write = std::copy(glue.begin(), glue.end(), write);
        const std::string_view part = words[i];
        write = std::copy(part.begin(), part.end(), write);
    }
    return space->put(Layout::text, out, size);
}
} // namespace hap::rt::transient
