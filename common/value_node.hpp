#pragma once

#include <cstddef>
#include <cstdint>

// A small constant byte or text vector has the same descriptor as
// a borrowed slice. A null data pointer means that the bytes follow
// immediately. Both the object writer and the runtime use this layout.
namespace hap::rt::transient {
enum class Layout : uint16_t {
    text,
    bytes,
    fields,
    range,
    strings,
    box,
    flags,
    forward,
    slots,
    closure,
    positions,
    indices,
    vector_form,
    boxes,
    integers,
    list,
    byte_matrix,
    rows
};

constexpr bool vector_layout(Layout layout) {
    return layout == Layout::bytes || layout == Layout::strings || layout == Layout::flags ||
           layout == Layout::positions || layout == Layout::indices || layout == Layout::boxes ||
           layout == Layout::integers || layout == Layout::rows;
}
constexpr bool leading_extent(Layout layout) {
    return layout == Layout::byte_matrix || vector_layout(layout);
}

struct alignas(8) Node {
    Layout layout;
    // Private storage information. Zero for literals and ordinary
    // views. It is never part of equality, shape or publication.
    uint16_t auxiliary;
    uint32_t size;
    const void* data;

    Node() = default;
    constexpr Node(Layout kind, uint32_t n, const void* payload, uint16_t extra = 0)
        : layout(kind), auxiliary(extra), size(n), data(payload) {}
};
static_assert(sizeof(Layout) == 2 && offsetof(Node, auxiliary) == 2);
static_assert(sizeof(Node) == 16 && offsetof(Node, size) == 4 && offsetof(Node, data) == 8);
} // namespace hap::rt::transient
