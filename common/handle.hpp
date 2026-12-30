#pragma once

#include "common/shape.hpp"

#include <memory>
#include <utility>

// Handle layout shared by the compiler's native calling convention and
// the matching host runtime. Captures are contiguous handles. The target
// emitter needs their stride, never the representation of the payload.
namespace hap::rt {
enum class Kind {
    any,
    integer,
    rational,
    i8,
    i16,
    i32,
    i64,
    u8,
    u16,
    u32,
    u64,
    f32,
    f64,
    flag,
    text,
    character,
    unit,
    record,
    box,
    alternative,
    verb,
    request,
    view,
    range,
    opaque
};
struct Storage;
struct V {
    Kind kind = Kind::any;
    bool form = false;
    Shape shape;
    std::shared_ptr<Storage> payload;

    // Keep both tags in one word. Handles occur inline in closure
    // environments, record fields and temporary stack slots.
    V() = default;
    V(Kind type, Shape axes, bool is_form, std::shared_ptr<Storage> data) noexcept
        : kind(type), form(is_form), shape(std::move(axes)), payload(std::move(data)) {}

    size_t size() const {
        return shape.empty() ? 1 : shape.size() == 1 ? shape[0].length : volume(shape);
    }
    bool scalar() const {
        return shape.empty();
    }
    bool writable() const;
    template <class T> const T& get() const;
    template <class T> T& write();
};
using P = const V*;
} // namespace hap::rt
