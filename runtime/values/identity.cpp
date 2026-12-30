#include "values/space.hpp"
#include "values/equal.hpp"
#include "common/recovery_cost.hpp"

namespace hap::rt::transient {
namespace {
bool simple(Word x) {
    return x && (x & mask) != object_tag && (x & mask) != 0 && !bound(x);
}

bool numeric_vector(Layout layout) {
    return layout == Layout::indices || layout == Layout::integers || layout == Layout::positions;
}

// Positions are compact ℤ ordinals, indices are u32. Their physical
// widths agree but their public element types do not. A materialized
// exact integer outside the signed range cannot equal either compact
// representation.
Word vector_match(const Node& a, Word other) {
    const auto indexed = a.layout == Layout::indices;
    const auto wide = a.layout == Layout::integers;
    const auto ordinal = [](const Node& v, size_t i) -> int64_t {
        if (v.layout == Layout::integers)
            return number_value(static_cast<const Word*>(v.data)[i]);
        return static_cast<const uint32_t*>(v.data)[i];
    };
    if (auto b = node_of(other)) {
        if (!numeric_vector(b->layout))
            return b->layout == Layout::flags || b->layout == Layout::bytes || b->layout == Layout::strings
                       ? no
                       : 0;
        if (a.size != b->size || indexed != (b->layout == Layout::indices))
            return no;
        if (a.layout == b->layout) {
            const size_t width = wide ? sizeof(Word) : sizeof(uint32_t);
            return truth_word(!a.size || a.data == b->data || !std::memcmp(a.data, b->data, width * a.size));
        }
        for (size_t i = 0; i < a.size; ++i)
            if (ordinal(a, i) != ordinal(*b, i))
                return no;
        return yes;
    }

    auto v = handle(other);
    if (!v)
        return 0;
    if (v->kind != (indexed ? Kind::u32 : Kind::integer) || v->form || v->shape.size() != 1 ||
        named(v->shape) || !v->shape.front().variable.empty() || v->shape.front().length != a.size)
        return no;
    if (!v->payload)
        return 0;
    if (indexed) {
        const auto* data = v->payload->get_if<std::vector<uint32_t>>();
        if (!data || data->size() != a.size)
            return 0;
        return truth_word(std::equal(data->begin(), data->end(), static_cast<const uint32_t*>(a.data)));
    }
    const auto* data = v->payload->get_if<Numbers>();
    if (!data || data->size() != a.size)
        return 0;
    for (size_t i = 0; i < a.size; ++i) {
        int64_t n;
        if (!(*data)[i].n.fits_signed(n) || n != ordinal(a, i))
            return no;
    }
    return yes;
}

// Do not shortcut a verb, request, resource or other object whose
// structural comparison can diagnose a fault. A decline keeps the
// checked comparison and its original source location.
bool plain(Word x) {
    if (auto n = node_of(x))
        return n->layout == Layout::text || n->layout == Layout::bytes || n->layout == Layout::strings ||
               n->layout == Layout::vector_form || n->layout == Layout::flags || numeric_vector(n->layout);
    if (auto v = handle(x))
        return v->kind != Kind::any && v->kind <= Kind::unit;
    return x != wildcard && simple(x);
}

struct Match {
    unsigned remaining = RecoveryCost::limit;

    Word fields(std::span<const Field> first, Word other, unsigned depth) {
        if (auto node = object(other, Layout::fields)) {
            if (first.size() != node->size)
                return no;
            auto next = static_cast<const Field*>(node->data);
            for (size_t i = 0; i < first.size(); ++i) {
                auto& a = first[i];
                auto& b = next[i];
                // A different key in a multi-field row can shift the
                // order of the remaining checks. Let the full comparator
                // resolve it in case an earlier common key can fault.
                if (a.code != b.code || ((a.code & full_name) && !equal_bytes(a.key(), b.key())))
                    return first.size() == 1 ? no : 0;
                if (auto result = compare(a.value, b.value, depth + 1); result != yes)
                    return result;
            }
            return yes;
        }
        auto v = handle(other);
        if (!v || !v->scalar() || v->kind != Kind::record || !v->payload)
            return plain(other) ? no : 0;
        const auto& row = v->get<Fields>();
        if (first.size() != row.size())
            return no;
        auto it = row.begin();
        bool form = true;
        for (auto& a : first) {
            if (!equal_bytes(a.key(), it->first))
                return first.size() == 1 ? no : 0;
            if (auto result = compare(a.value, borrow(&it->second), depth + 1); result != yes)
                return result;
            form &= it->second.form;
            ++it;
        }
        return form == v->form ? yes : 0;
    }

    Word boxed(const Node& box, Word y, unsigned depth) {
        auto item = *static_cast<const Word*>(box.data);
        if (auto other = object(y, Layout::box))
            return compare(item, *static_cast<const Word*>(other->data), depth + 1);
        auto v = handle(y);
        if (!v || v->kind != Kind::box || !v->scalar() || !v->payload)
            return plain(y) ? no : 0;
        const auto& cells = v->get<Cells>();
        if (cells.size() != 1 || cells.front().form != v->form)
            return 0;
        return compare(item, borrow(&cells.front()), depth + 1);
    }

    Word compare(Word x, Word y, unsigned depth) {
        if (!remaining || depth > RecoveryCost::levels)
            return 0;
        --remaining; // Include every occurrence of a shared subtree.
        if (auto a = object(x, Layout::fields))
            return fields({static_cast<const Field*>(a->data), a->size}, y, depth);
        if (auto b = object(y, Layout::fields))
            return fields({static_cast<const Field*>(b->data), b->size}, x, depth);
        if (auto a = object(x, Layout::box))
            return boxed(*a, y, depth);
        if (auto b = object(y, Layout::box))
            return boxed(*b, x, depth);
        return plain(x) && plain(y) ? same(x, y) : 0;
    }
};
Word comparison_result(Word hit, bool different) {
    return hit ? truth_word((hit == yes) != different) : 0;
}
} // namespace

Word same(Word x, Word y) {
    if (auto left = node_of(x)) {
        if (auto right = node_of(y); right && left->layout == right->layout &&
                                     (left->layout == Layout::text || left->layout == Layout::bytes))
            return truth_word(left->size == right->size && equal_bytes(contents(*left), contents(*right)));
    }
    auto a = scalar(x), b = scalar(y);
    if (simple(a) && simple(b))
        return truth_word(a == b);
    if (simple(a) || simple(b)) {
        // Primitive forms and representable scalars have a unique
        // encoding. Remaining integer handles lie outside the interval.
        return no;
    }
    auto vector_form = [](const Node* form, Word other) -> Word {
        auto base = vector_element(*form);
        if (!primitive_form(base))
            return 0;
        if (auto node = object(other, Layout::vector_form))
            return truth_word(vector_element(*node) == base);
        auto v = handle(other);
        return truth_word(v && v->form && form_word(v->kind) == base && v->shape.size() == 1 &&
                          !named(v->shape) && v->shape.front().length == unknown &&
                          v->shape.front().variable.empty());
    };
    if (auto form = object(x, Layout::vector_form))
        return vector_form(form, y);
    if (auto form = object(y, Layout::vector_form))
        return vector_form(form, x);
    if (object(y, Layout::strings) && !object(x, Layout::strings))
        std::swap(x, y);
    if (auto left = object(x, Layout::strings)) {
        if (auto v = handle(y); v && v->kind == Kind::text && !v->form && v->shape.size() == 1 &&
                                !named(v->shape) && v->shape.front().variable.empty()) {
            const auto& words = v->get<Strings>();
            auto data = static_cast<const TextItem*>(left->data);
            return truth_word(words.size() == left->size && std::equal(words.begin(), words.end(), data));
        }
        auto right = object(y, Layout::strings);
        if (!right)
            return 0;
        if (left->size != right->size)
            return no;
        auto first = static_cast<const TextItem*>(left->data);
        return truth_word(std::equal(first, first + left->size, static_cast<const TextItem*>(right->data)));
    }
    if (object(x, Layout::fields) || object(y, Layout::fields) || object(x, Layout::box) ||
        object(y, Layout::box))
        return Match{}.compare(x, y, 0);
    std::string_view first, second;
    if (text_span(x, first))
        return truth_word(text_span(y, second) && equal_bytes(first, second));
    if (byte_span(x, first))
        return truth_word(byte_span(y, second) && equal_bytes(first, second));
    if (auto left = node_of(x); left && numeric_vector(left->layout))
        return vector_match(*left, y);
    if (auto right = node_of(y); right && numeric_vector(right->layout))
        return vector_match(*right, x);
    if (object(x, Layout::flags) || object(y, Layout::flags))
        return truth_word(flags_span(x, first) && flags_span(y, second) && equal_bytes(first, second));
    if (auto p = handle(x); p && handle(y))
        return truth_word(identical(*p, *handle(y)));
    return 0;
}

// A private record observed only for equality need never enter the
// scratch region. The header carries the count and equality polarity.
// Names have the same packing as a normal compact constructor.
HAP_ENTRY Word hp_local_match_fields(Word data, Word first, const char* keys, Space*, Word second) {
    const auto count = static_cast<unsigned char>(*keys++);
    const bool different = *keys++ != 0;
    Field fields[2];
    fields[0] = Field::read(keys, first);
    if (count == 2)
        fields[1] = Field::read(keys, second);
    Match m;
    --m.remaining;
    return comparison_result(m.fields({fields, count}, data, 0), different);
}

// The compiler has checked that the two sorted key sequences agree.
HAP_ENTRY Word hp_local_match_pair(Word a, Word b, Word c, Space*, Word d, Word different) {
    Match m;
    --m.remaining;
    auto first = m.compare(a, b, 1);
    return comparison_result(first == yes ? m.compare(c, d, 1) : first, different != 0);
}
} // namespace hap::rt::transient
