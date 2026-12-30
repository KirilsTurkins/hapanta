#include "values/publication.hpp"

namespace hap::rt::transient {
namespace {
// A vector of equal scalar text records needs only references to rows.
// Even an empty slice retains a witness of its original element type.
const Node* witness(const Node& rows) {
    return object(*static_cast<const Word*>(rows.data), Layout::fields);
}
bool all_text(const Node& row) {
    auto fields = static_cast<const Field*>(row.data);
    for (size_t i = 0; i < row.size; ++i)
        if (primitive(fields[i].value) != form_word(Kind::text))
            return false;
    return row.size != 0;
}
bool alike(const Node& x, const Node& y, bool pattern) {
    if (x.size != y.size)
        return false;
    auto first = static_cast<const Field*>(x.data);
    auto second = static_cast<const Field*>(y.data);
    for (size_t i = 0; i < x.size; ++i)
        if (first[i].code != second[i].code ||
            ((first[i].code & full_name) && first[i].key() != second[i].key()) ||
            (pattern && scalar(second[i].value) != form_word(Kind::text)))
            return false;
    return true;
}
bool typed_empty(const V& data, const Node& row) {
    if (data.kind != Kind::record || data.form || data.shape.size() != 1 || named(data.shape) ||
        !data.shape[0].variable.empty() || data.size() || !data.payload)
        return false;
    const auto& proto = data.payload->element();
    if (proto.kind != Kind::record || !proto.form || !proto.scalar())
        return false;
    const auto& sample = proto.get<Fields>();
    if (sample.size() != row.size)
        return false;
    const auto* expected = static_cast<const Field*>(row.data);
    size_t i = 0;
    for (auto& [key, field] : sample)
        if (expected[i++].key() != key || scalar(borrow(&field)) != form_word(Kind::text))
            return false;
    return true;
}
} // namespace

HAP_ENTRY Word hp_local_push(Word list, Word item, Word, Space* space) {
    auto last = list ? object(list, Layout::list) : nullptr;
    if ((list && !last) || !item || (last && last->size >= 32))
        return 0;
    size_t n = last ? last->size : 0;
    auto next = space->take<Word>(n + 1);
    if (!next)
        return 0;
    if (last)
        std::copy_n(static_cast<const Word*>(last->data), n, next);
    next[n] = item;
    return space->put(Layout::list, next, n + 1);
}
HAP_ENTRY Word hp_local_stack(Word list, Word, Word, Space* space) {
    if (!list) {
        static const V empty = allocate(form(Kind::any), vector_shape(0));
        return borrow(&empty);
    }
    auto data = object(list, Layout::list);
    if (!data || !data->size)
        return 0;
    auto items = static_cast<const Word*>(data->data);
    if (auto result = stacked(*space, items, data->size))
        return result;
    // A single nested record can be the first entry in an owned array.
    // Its complete element description is needed even after deletion.
    if (data->size != 1 || (!object(*items, Layout::fields) && !handle(*items)))
        return 0;
    unsigned visits = 128;
    auto value = publish(*items, 0, visits);
    if (!value || value->kind != Kind::record || value->form || !value->scalar())
        return 0;
    return borrow(keep(assemble(Cells{*value}, vector_shape(1))));
}

Word stacked(Space& space, const Word* cells, size_t n) {
    if (!n)
        return 0;
    if (boolean(*cells)) {
        auto flags = space.take<uint8_t>(n);
        if (!flags)
            return 0;
        for (size_t i = 0; i < n; ++i) {
            auto bit = boolean(cells[i]);
            if (!bit)
                return 0;
            flags[i] = bit == yes;
        }
        return space.put(Layout::flags, flags, n);
    }
    if (object(*cells, Layout::box)) {
        for (size_t i = 0; i < n; ++i)
            if (!object(cells[i], Layout::box) || is_form(cells[i]) != no)
                return 0;
        return boxed(space, cells, n, *cells);
    }
    if (auto row = object(*cells, Layout::fields)) {
        if (!all_text(*row))
            return 0;
        for (size_t i = 1; i < n; ++i) {
            auto next = object(cells[i], Layout::fields);
            if (!next || !all_text(*next) || !alike(*row, *next, false))
                return 0;
        }
        return space.put(Layout::rows, cells, n);
    }
    if (primitive(*cells) == form_word(Kind::integer)) {
        auto values = space.take<Word>(n);
        if (!values)
            return 0;
        for (size_t i = 0; i < n; ++i) {
            values[i] = scalar(cells[i]);
            if ((values[i] & mask) != number_tag)
                return 0;
        }
        return space.put(Layout::integers, values, n);
    }
    if (primitive(*cells) == form_word(Kind::text)) {
        auto words = space.take<TextItem>(n);
        if (!words)
            return 0;
        for (size_t i = 0; i < n; ++i)
            if (!words[i].read(cells[i]))
                return 0;
        return space.put(Layout::strings, words, n);
    }
    return 0;
}

Word boxed(Space& space, const Word* items, size_t n, Word witness) {
    auto vector = space.take<Boxes>();
    if (!vector)
        return 0;
    *vector = {items, witness};
    return space.put(Layout::boxes, vector, n);
}
const Node* box_vector(Word x, Space& space) {
    if (auto local = object(x, Layout::boxes))
        return local;
    auto value = handle(x);
    if (!value || value->form || value->kind != Kind::box || value->shape.size() != 1 ||
        named(value->shape) || !value->shape[0].variable.empty() || value->size() > 64)
        return nullptr;
    auto& cells = value->get<Cells>();
    auto data = space.take<Word>(std::max<size_t>(1, cells.size()));
    if (!data || cells.size() != value->size())
        return nullptr;
    for (size_t i = 0; i < cells.size(); ++i)
        data[i] = borrow(&cells[i]);
    return node_of(boxed(space, data, cells.size(), x));
}
Word append_boxes(Word x, const Node& right, Space& space) {
    auto left = box_vector(x, space);
    if (!left || left->size + right.size > 64)
        return 0;
    if (!right.size)
        return x;
    auto result = space.take<Word>(left->size + right.size);
    if (!result)
        return 0;
    std::copy_n(boxes(*left).items, left->size, result);
    std::copy_n(boxes(right).items, right.size, result + left->size);
    return boxed(space, result, left->size + right.size, boxes(*left).witness);
}

Word append_rows(Word x, Word y, Space& space) {
    auto b = object(y, Layout::rows);
    if (!b)
        return 0;
    if (auto v = handle(x))
        return typed_empty(*v, *witness(*b)) ? y : 0;
    auto a = object(x, Layout::rows);
    if (!a || a->size + b->size > 64 || !alike(*witness(*a), *witness(*b), false))
        return 0;
    if (!a->size || !b->size)
        return a->size ? x : y;
    auto items = space.take<Word>(a->size + b->size);
    if (!items)
        return 0;
    std::copy_n(static_cast<const Word*>(a->data), a->size, items);
    std::copy_n(static_cast<const Word*>(b->data), b->size, items + a->size);
    return space.put(Layout::rows, items, a->size + b->size);
}
Word accept_rows(const Node& rows, const Node& pattern) {
    return alike(*witness(rows), pattern, true) ? yes : 0;
}
Word column(const Node& rows, std::string_view key, Space& space) {
    if (!rows.size)
        return 0;
    // stacked() and append_rows() verified the same sorted schema
    // for every row. Each subsequent slice keeps that invariant.
    auto sample = witness(rows);
    auto fields = static_cast<const Field*>(sample->data);
    size_t index = 0;
    while (index < sample->size && fields[index].key() != key)
        ++index;
    if (index == sample->size)
        return 0;
    auto words = space.take<TextItem>(rows.size);
    if (!words)
        return 0;
    auto data = static_cast<const Word*>(rows.data);
    for (size_t i = 0; i < rows.size; ++i) {
        auto row = static_cast<const Field*>(node_of(data[i])->data);
        if (!words[i].read(row[index].value))
            return 0;
    }
    return space.put(Layout::strings, words, rows.size);
}
} // namespace hap::rt::transient
