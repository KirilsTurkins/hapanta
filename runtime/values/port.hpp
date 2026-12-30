#pragma once

#include "core/algorithm.hpp"
#include "values/entry.hpp"
#include "values/publication.hpp"

namespace hap::rt::transient {
// A unary request may lend an immediate argument to a scoped operation.
// A zero answer is permitted only before the operation has committed.
// Delayed requests always retain ordinary owned values.
using Immediate = std::function<Word(Word, Space&, Site)>;
V port(Operation owned, Immediate immediate);

} // namespace hap::rt::transient
