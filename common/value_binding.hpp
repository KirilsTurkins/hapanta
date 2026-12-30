#pragma once

#include "common/value_word.hpp"
#include "common/byte_shape.hpp"
#include "common/call_pattern.hpp"
#include "common/request_entry.hpp"
#include <type_traits>

namespace hap::rt::transient {
// A captured verb can use a sole equation when its argument checks
// need no dimension bindings, frame selection or lifted execution.
// Unsupported descriptions always keep the full selector.
struct Parameter {
    enum class Test : uint8_t { any, form, yes, no, scalar, vector, unsupported };
    Test test = Test::any;
    Kind kind = Kind::any;
};
// A captured, untyped request can pass both arguments through
// unchanged. All intermediate owners remain pinned by this binding.
struct Bound;
struct RequestChain {
    const Bound* destination;
    const char* performed;
    unsigned skipped;
};
// The original handle remains available if it escapes or is inspected.
// The low three bits 110 with a zero address denote the wildcard.
struct Bound {
    P owner;
    // The owner retains the original selector. A null body caches
    // only a proved byte predicate. It must never enter a method.
    Method body;
    union {
        Word env;
        ByteKernel predicate;
    };
    bool dyad;
    bool effect;
    Parameter left, right;
    // Only pure equations can use this entry. The compiler tests
    // both this selector and the current argument representation.
    CallPattern pattern = CallPattern::other;
    RequestEntry request = RequestEntry::general;
    const RequestChain* chain = nullptr;
};
static_assert(std::is_standard_layout_v<Bound> && alignof(Bound) >= 8);
inline const Bound* bound(Word verb) {
    return (verb & mask) == wildcard ? reinterpret_cast<const Bound*>(verb - wildcard) : nullptr;
}
inline const Bound* bound_method(Word verb) {
    auto entry = bound(verb);
    return entry && entry->body ? entry : nullptr;
}

} // namespace hap::rt::transient
