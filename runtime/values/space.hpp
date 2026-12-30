#pragma once

#include "common/value_space.hpp"
#include "common/value_binding.hpp"
#include "common/value_node.hpp"
#include "common/value_field.hpp"
#include "core/value.hpp"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <new>
#include <span>

namespace hap::rt::transient {
// Nodes cannot outlive one attempt. Bytes either come from a live argument,
// an immutable COFF literal or this thread's bounded scratch allocation.
// The descriptors themselves have no destructors. Ordinary helpers
// can also pin backing values on the thread's separate handle stack.
struct Slots {
    Word* items;
    mutable uint32_t size;
};
struct LocalRule {
    Method body;
    Word env;
    bool dyad;
};
Parameter parameter(const V& pattern, bool needs_form, bool cell);
// Every slice, including an empty one, keeps the left element
// prototype. A zero witness denotes a partition of variable-width bytes.
struct Boxes {
    const Word* items;
    Word witness;
};
inline const Boxes& boxes(const Node& node) {
    return *static_cast<const Boxes*>(node.data);
}
struct ByteMatrix {
    std::string_view bytes;
    unsigned width;
};
struct Interval {
    int64_t first, end;
};
struct Space : SpaceState {
    // Older descriptors cannot borrow data allocated by a younger call.
    // Immutable object literals can also live outside the scratch region.
    bool in_suffix(Word value, size_t mark) const {
        const auto offset = value - object_tag - reinterpret_cast<Word>(bytes);
        return (value & mask) == object_tag && offset >= mark && offset < cursor;
    }

    // Discard the scratch of a pure child when it returns a scalar, an
    // owned handle or an immutable descriptor that predates this call.
    // A view into storage owned by the caller needs only its descriptor.
    Word finish(Word answer, size_t mark) {
        if (cursor == mark)
            return answer;
        if (!in_suffix(answer, mark)) {
            cursor = mark;
            return answer;
        }
        const auto node = *reinterpret_cast<const Node*>(answer - object_tag);
        if (node.layout != Layout::text && node.layout != Layout::bytes && node.layout != Layout::flags)
            return answer;
        const auto offset = reinterpret_cast<Word>(node.data) - reinterpret_cast<Word>(bytes);
        if (offset >= mark && offset < cursor)
            return answer;
        cursor = mark;
        return put(node.layout, node.data, node.size);
    }

    template <class T> static constexpr size_t extent(size_t n) {
        return (sizeof(T) * n + 7) & ~size_t{7};
    }
    template <class T> T* take(size_t n = 1) {
        static_assert(alignof(T) <= 8 && std::is_trivially_destructible_v<T> &&
                      std::is_trivially_copyable_v<T>);
        if (n > (capacity - cursor) / sizeof(T))
            return nullptr;
        auto at = bytes + cursor;
        cursor += extent<T>(n);
        return ::new (static_cast<void*>(at)) T[n];
    }
    // An auxiliary link is local to this scratch region. The caller
    // checks the descriptor kind before choosing the associated type.
    static constexpr uint16_t link(size_t offset) {
        static_assert(capacity / sizeof(Word) <= UINT16_MAX);
        return static_cast<uint16_t>(offset / sizeof(Word) + 1);
    }
    template <class T> T* linked(uint16_t index) const {
        if (!index)
            return nullptr;
        const auto offset = size_t(index - 1) * sizeof(Word);
        if (offset + sizeof(T) > cursor)
            return nullptr;
        return std::launder(reinterpret_cast<T*>(bytes + offset));
    }
    Word put(Layout layout, const void* data, size_t size, uint16_t auxiliary = 0) {
        if (size > UINT32_MAX)
            return 0;
        auto node = take<Node>();
        if (!node)
            return 0;
        *node = {layout, static_cast<uint32_t>(size), data, auxiliary};
        return reinterpret_cast<Word>(node) | object_tag;
    }
    // Reserve the available suffix while emitting a variable number of
    // elements. The writer may only fill its own span. An oversized
    // result declines, and a short result retains just the used prefix.
    template <class T, class Fill> Word generate(Layout layout, size_t maximum, Fill fill) {
        static_assert(std::is_trivially_default_constructible_v<T>);
        const auto free = capacity - cursor;
        if (free < sizeof(Node) + extent<T>(1))
            return 0;
        const auto limit = std::min(maximum, (free - sizeof(Node)) / sizeof(T));
        const auto mark = cursor;
        auto data = take<T>(std::max<size_t>(1, limit));
        const auto used = fill(std::span<T>(data, limit));
        if (used > limit) {
            cursor = mark;
            return 0;
        }
        cursor = mark + extent<T>(std::max<size_t>(1, used));
        return put(layout, data, used);
    }
    Word span(Layout layout, std::string_view s) {
        return put(layout, s.empty() ? "" : s.data(), s.size());
    }
};
static_assert(std::is_standard_layout_v<Space> && sizeof(Space) == sizeof(SpaceState));
inline Word borrow(P x) {
    return reinterpret_cast<Word>(x);
}
inline P handle(Word x) {
    if ((x & mask) == 0)
        return reinterpret_cast<P>(x);
    auto target = bound(x);
    return target ? target->owner : nullptr;
}
inline const Node* node_of(Word x) {
    return (x & mask) == object_tag ? reinterpret_cast<const Node*>(x - object_tag) : nullptr;
}
inline const Node* object(Word x, Layout layout) {
    auto node = node_of(x);
    return node && node->layout == layout ? node : nullptr;
}
// Runtime dimensions point to their element. A literal dimension
// stores the element word directly after the read-only descriptor.
inline Word vector_element(const Node& node) {
    if (node.data)
        return *static_cast<const Word*>(node.data);
    Word item;
    std::memcpy(&item, &node + 1, sizeof(item));
    return item;
}
inline std::string_view contents(const Node& node) {
    auto bytes = node.data ? node.data : static_cast<const void*>(&node + 1);
    return {static_cast<const char*>(bytes), node.size};
}
// Only a nonzero, untagged value can hold an ordinary scalar.
// A bound call points to a verb and already has its required encoding.
Word decode_scalar(P v);
inline Word scalar(Word x) {
    return x && !(x & mask) ? decode_scalar(reinterpret_cast<P>(x)) : x;
}
inline bool number(Word x, int64_t& n) {
    x = scalar(x);
    if ((x & mask) != number_tag)
        return false;
    n = number_value(x);
    return true;
}
inline Word boolean(Word x) {
    x = scalar(x);
    return x == no || x == yes ? x : 0;
}
inline Word primitive(Word x) {
    if (x == no || x == yes)
        return form_word(Kind::flag);
    if (x == nothing)
        return form_word(Kind::unit);
    if ((x & mask) == byte_tag)
        return form_word(Kind::u8);
    if ((x & mask) == index_tag)
        return form_word((x & wide_bit) ? Kind::u64 : Kind::u32);
    if ((x & mask) == fixed_tag)
        return form_word(Kind::i64);
    if ((x & mask) == number_tag)
        return form_word(Kind::integer);
    if (object(x, Layout::text))
        return form_word(Kind::text);
    if (auto v = handle(x); v && v->scalar() && !v->form && v->kind <= Kind::unit)
        return form_word(v->kind);
    return 0;
}
bool text_span(Word, std::string_view&);
bool byte_span(Word, std::string_view&);
Word next_batch(Space& space, Word a, Word b, Site sites);
Word forward(Space&, P fn, Word a, Word b, Site call, Site performed);
Word is_form(Word);
Word field_value(Word, std::string_view key);
Word row(Space&, Field*, size_t);
Word tag_value(Space&, std::string_view key, Word x);
Word same(Word, Word);
Word indexed_record(P fn, const Node& query, P source, Site plan, Space& space);
Word enclose(Space&, Word);
Word shift_indices(Word data, Word amount, Space& space, bool subtract);
Word stacked(Space&, const Word*, size_t);
Word boxed(Space&, const Word*, size_t, Word witness);
const Node* box_vector(Word, Space&);
Word append_boxes(Word, const Node&, Space&);
Word append_rows(Word x, Word y, Space&);
Word accept_rows(const Node& rows, const Node& pattern);
Word column(const Node& rows, std::string_view key, Space&);
Word column(const V& data, std::string_view key, Space& space);
Word mapped_bytes(Word verb, Word data, Space& space);
Word mapped_rows(Word verb, const Node& data, Space& space);
HAP_ENTRY Word hp_local_call(Word verb, Word a, Word b, Space* space);
Word text_equal(Word x, Word y, Space& space, bool equal);
// A string vector stores the same immutable descriptors that scalar
// text operations consume. A selection borrows an element directly.
struct TextItem {
    Node node;

    bool assign(std::string_view s) {
        if (s.size() > UINT32_MAX)
            return false;
        node = {Layout::text, static_cast<uint32_t>(s.size()), s.empty() ? "" : s.data()};
        return true;
    }
    bool read(Word value) {
        std::string_view s;
        return text_span(value, s) && assign(s);
    }
    Word ref() const& {
        return reinterpret_cast<Word>(&node) | object_tag;
    }
    operator std::string_view() const {
        return contents(node);
    }
    bool operator==(const TextItem& other) const {
        return contents(node) == contents(other.node);
    }
    bool operator==(std::string_view other) const {
        return contents(node) == other;
    }
};
static_assert(sizeof(TextItem) == sizeof(Node) && offsetof(TextItem, node) == 0);
bool strings_span(Word, Space&, std::span<const TextItem>&);
bool flags_span(Word, std::string_view&);
} // namespace hap::rt::transient
