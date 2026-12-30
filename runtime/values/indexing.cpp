#include "values/space.hpp"
#include "values/fragment.hpp"
#include "values/utf8.hpp"
#include "common/byte_window.hpp"
#include "common/value_ordinal.hpp"
#include "values/integers.hpp"
#include "core/slice.hpp"
#include "core/columns.hpp"
#include "array/array.hpp"

namespace hap::rt::transient {
namespace {
bool ordinal_value(Word x, int64_t& n) {
    return bracket_ordinal(scalar(x), n);
}
bool bracket(Interval bounds, Fragment& result) {
    if (bounds.first < 0 || bounds.end < bounds.first || static_cast<size_t>(bounds.end) > result.length)
        return false;
    result = {static_cast<size_t>(bounds.first), static_cast<size_t>(bounds.end - bounds.first)};
    return true;
}

bool text_boundary(std::string_view input, size_t i) {
    return i == input.size() || (static_cast<unsigned char>(input[i]) & 0xc0) != 0x80;
}

bool index(Word key, size_t size, size_t& pos) {
    int64_t n;
    if (!ordinal_value(key, n) || size > INT64_MAX)
        return false;
    if (n < 0)
        n += static_cast<int64_t>(size);
    pos = static_cast<size_t>(n);
    return pos < size;
}

// Once a key is known to be an ordinal, one layout dispatch covers
// all temporary vectors. No mask, gather or range needs to be built.
Word element(const Node& data, size_t i) {
    switch (data.layout) {
    case Layout::bytes:
        return byte_word(static_cast<uint8_t>(contents(data)[i]));
    case Layout::flags:
        return truth_word(contents(data)[i] != 0);
    case Layout::strings:
        return static_cast<const TextItem*>(data.data)[i].ref();
    case Layout::positions:
        return number_word(static_cast<const uint32_t*>(data.data)[i]);
    case Layout::indices:
        return index_word(static_cast<const uint32_t*>(data.data)[i]);
    case Layout::integers:
    case Layout::rows:
        return static_cast<const Word*>(data.data)[i];
    case Layout::boxes:
        return boxes(data).items[i];
    default:
        return 0;
    }
}

Word element(const V& data, size_t i, Space& space) {
    switch (data.kind) {
    case Kind::integer: {
        const auto* numbers = data.payload->get_if<Numbers>();
        int64_t n;
        return numbers && numbers->size() == data.size() && (*numbers)[i].n.fits_signed(n) ? number_word(n)
                                                                                           : 0;
    }
    case Kind::u64:
        return wide_word(elements<uint64_t>(data)[i]);
    case Kind::u32:
        return index_word(elements<uint32_t>(data)[i]);
    case Kind::box:
    case Kind::record: {
        auto cells = data.payload->get_if<Cells>();
        if (!cells || cells->size() != data.size() ||
            (data.kind == Kind::box && (*cells)[i].kind != Kind::box))
            return 0;
        return borrow(&(*cells)[i]);
    }
    case Kind::text:
        return space.span(Layout::text, data.get<Strings>()[i]);
    case Kind::u8:
    case Kind::flag: {
        if (named(data.shape) || !data.shape.front().variable.empty())
            return 0;
        auto raw = elements<uint8_t>(data)[i];
        return data.kind == Kind::flag ? truth_word(raw != 0) : byte_word(raw);
    }
    default:
        return 0;
    }
}

Word masked(Word x, std::string_view selected, Space& space) {
    if (auto v = handle(x); v && v->kind == Kind::record && !v->form && v->shape.size() == 1 &&
                            !named(v->shape) && v->size() == selected.size() && v->size() <= 64) {
        auto selector =
            stored(Kind::flag, Flags(selected.begin(), selected.end()), vector_shape(selected.size()));
        return borrow(keep(select(*v, selector)));
    }
    // Filtering text used to decline after computing the mask and
    // replay the enclosing function. Both representations carry views
    // that can be copied into a bounded slice of the same workspace.
    auto filter = [&]<class T>(std::span<const T> items, Layout layout) -> Word {
        if (!items.data() || items.size() != selected.size())
            return 0;
        return space.generate<T>(layout, items.size(), [&](std::span<T> out) {
            size_t n = 0;
            for (size_t i = 0; i < items.size(); ++i) {
                if (!selected[i])
                    continue;
                if (n == out.size())
                    return selected.npos;
                out[n++] = items[i];
            }
            return n;
        });
    };
    std::span<const TextItem> words;
    if (strings_span(x, space, words))
        return filter(words, Layout::strings);
    return filter(small_integers(x, space), Layout::integers);
}

Word gathered(Word x, const Node& positions, Space& space) {
    std::span<const TextItem> words;
    if (!strings_span(x, space, words))
        return 0;
    auto out = space.take<TextItem>(std::max<uint32_t>(1, positions.size));
    if (!out)
        return 0;
    for (size_t j = 0; j < positions.size; ++j) {
        auto pos = static_cast<const uint32_t*>(positions.data)[j];
        if (pos >= words.size())
            return 0;
        out[j] = words[pos];
    }
    return space.put(Layout::strings, out, positions.size);
}
} // namespace

HAP_ENTRY Word hp_local_range(Word a, Word b, Word, Space* space) {
    auto range = space->take<Interval>();
    if (!range || !ordinal_value(a, range->first) || !ordinal_value(b, range->end))
        return 0;
    return space->put(Layout::range, range, 1);
}

HAP_ENTRY Word hp_local_window(Word x, Word a, Word b, Space* space, Word code, Utf8Prefix prefix) {
    const auto window = ByteWindow::read(code);
    std::string_view input;
    if (window.from_text) {
        if (!text_span(x, input) || input.size() > UINT32_MAX)
            return 0;
    } else if (!byte_span(x, input))
        return 0;

    Fragment slice{0, input.size()};
    if (window.first == SliceOp::range) {
        Interval bounds;
        if (!ordinal_value(a, bounds.first) || !ordinal_value(b, bounds.end) || !bracket(bounds, slice))
            return 0;
    } else {
        auto apply = [&](SliceOp op, Word value) {
            int64_t count;
            return op == SliceOp::none ||
                   (number(value, count) && slice.shorten(count, op == SliceOp::take) &&
                    slice.length <= UINT32_MAX);
        };
        if (!apply(window.first, a) || !apply(window.second, b))
            return 0;
    }

    auto part = input.substr(slice.start, slice.length);
    if (!window.to_text)
        return space->span(Layout::bytes, part);
    if (window.from_text) {
        // A nonempty span of valid UTF-8 is valid exactly when both
        // endpoints are scalar boundaries. An empty span is always valid.
        if (slice.length &&
            (!text_boundary(input, slice.start) || !text_boundary(input, slice.start + slice.length)))
            return 0;
        if (slice.length == input.size())
            return x;
    } else if (invalid_offset(part, prefix) != part.npos)
        return 0;
    return space->span(Layout::text, part);
}

// A field of a positional row can be borrowed from its owner. Keep
// selection first, including its negative-index and bounds rules. A
// decline replays both operations with their separate fault locations.
HAP_ENTRY Word hp_local_select_field(Word data, Word key, const char* name, Space* space) {
    size_t i;
    if (const auto rows = object(data, Layout::rows))
        return index(key, rows->size, i) ? field_value(element(*rows, i), name) : 0;
    const auto rows = handle(data);
    if (!rows || rows->kind != Kind::record || rows->form || !rows->payload || rows->shape.size() != 1 ||
        !index(key, rows->size(), i))
        return 0;
    if (const auto columns = rows->payload->get_if<Columns>()) {
        const auto found = columns->values.find(name);
        if (found == columns->values.end())
            return 0;
        const auto& column = found->second;
        if (column.form || !column.payload || column.shape != rows->shape)
            return 0;
        return element(column, i, *space);
    }
    const auto row = element(*rows, i, *space);
    return row ? field_value(row, name) : 0;
}

HAP_ENTRY Word hp_local_select(Word x, Word key, const char* label, Space* space) {
    if (label && *label)
        return 0;
    if (key == form_word(Kind::integer)) {
        if (auto v = handle(x);
            v && v->shape.size() == 1 && v->kind == Kind::record && !v->form && v->payload)
            return borrow(&v->payload->element());
        if (auto v = handle(x); v && v->shape.size() == 1 && v->kind > Kind::any && v->kind <= Kind::unit)
            return form_word(v->kind);
        if (object(x, Layout::bytes))
            return form_word(Kind::u8);
        if (object(x, Layout::strings))
            return form_word(Kind::text);
        if (object(x, Layout::integers) || object(x, Layout::positions))
            return form_word(Kind::integer);
        return 0;
    }
    if (auto node = node_of(key)) {
        if (node->layout == Layout::positions)
            return gathered(x, *node, *space);
        if (node->layout == Layout::range) {
            std::string_view s;
            if (!byte_span(x, s))
                return 0;
            Fragment slice{0, s.size()};
            if (!bracket(*static_cast<const Interval*>(node->data), slice))
                return 0;
            return space->span(Layout::bytes, s.substr(slice.start, slice.length));
        }
    }
    if (auto node = node_of(x)) {
        size_t i;
        if (index(key, node->size, i))
            return element(*node, i);
    } else if (auto data = handle(x); data && data->shape.size() == 1 && !data->form && data->payload) {
        size_t i;
        if (index(key, data->size(), i))
            return element(*data, i, *space);
    }
    std::string_view flags;
    return flags_span(key, flags) ? masked(x, flags, *space) : 0;
}

HAP_ENTRY Word hp_local_shape(Word, Word, Word, Space*);
HAP_ENTRY Word hp_local_axes(Word, Word, Word, Space*);

// Keep general selection for masks, gathers and form selectors. For
// a single ordinal the descriptor already holds the answer. Negative
// indices use exactly the same normalization as ordinary brackets.
HAP_ENTRY Word hp_local_shape_item(Word key, Word x, Word, Space* space) {
    size_t i;
    if (auto data = node_of(x)) {
        if (vector_layout(data->layout) && index(key, 1, i))
            return number_word(data->size);
        if (data->layout == Layout::byte_matrix && index(key, 2, i))
            return number_word(i ? static_cast<const ByteMatrix*>(data->data)->width : data->size);
    } else if (auto v = handle(x); v && index(key, v->shape.size(), i)) {
        // One unresolved axis makes the entire shape a form, including
        // a selection of another dimension with a known length.
        for (const auto& axis : v->shape)
            if (axis.length == unknown)
                return 0;
        const auto n = v->shape[i].length;
        return n > INT64_MAX ? 0 : number_word(static_cast<int64_t>(n));
    }
    auto data = hp_local_shape(0, x, 0, space);
    return data ? hp_local_select(data, key, nullptr, space) : 0;
}
HAP_ENTRY Word hp_local_axis_item(Word key, Word x, Word, Space* space) {
    size_t i;
    if (auto v = handle(x); v && named(v->shape) && index(key, v->shape.size(), i))
        return space->span(Layout::text, v->shape[i].name);
    auto labels = hp_local_axes(0, x, 0, space);
    return labels ? hp_local_select(labels, key, nullptr, space) : 0;
}
} // namespace hap::rt::transient
