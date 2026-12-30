#pragma once

#include "values/space.hpp"
#include "common/recovery_cost.hpp"
#include <optional>

namespace hap::rt::transient {
// Before a request, check that each input needed by a possible
// continuation can be converted to an independently owned value.
bool recoverable(Space& space, Word x, unsigned& visits);
std::optional<V> publish(Word x, unsigned depth, unsigned& visits);
V materialize(Word value);

// Arguments backed by an existing handle stay borrowed. Other arguments
// live in this object for exactly one synchronous call.
struct Arguments {
    std::optional<V> left, right;
    P a{}, b{};
    bool prepare(Word l, Word r);
};
} // namespace hap::rt::transient
