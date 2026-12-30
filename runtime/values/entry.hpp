#pragma once

#include "common/value_word.hpp"
#include "common/byte_shape.hpp"
#include "common/request_entry.hpp"
#include "core/value.hpp"
#include <optional>

namespace hap::rt {
struct Rule;
struct Callable;
} // namespace hap::rt

namespace hap::rt::transient {
ByteKernel sole_map(P fn, ByteMode mode);
void bind(Rule&, Site destination = nullptr);
const Rule* indexed_literal(const Callable&, Word input);
Word captured(const Rule&);
// Called only after the ordinary selector has established this equation,
// including arity, lifting, effects and formal constraints.
// A present null pointer means the resumed body requested a tail call.
std::optional<P> attempt(Method method, P self, Word env, P left, P right, bool performed);
// A nested performed call preserves the active verb and normal depth.
// Its answer can remain in the caller's region until publication.
Word selected(P self, Method method, Word env, Word a, Word b, Space& caller, Site performed,
              RequestEntry entry);
Word direct_request(P self, Method method, Word env, Word a, Word b, Space& caller, RequestEntry entry);
std::optional<Word> execute(Method method, P self, Word env, Word a, Word b, bool performed, Space* caller);
P ordinary(P fn, P a, P b, Site site, unsigned depth);
Word complete(Word verb, Word a, Word b, Space& space, Site site);
Word indexed_position(P fn, Word query, Space& space);
Word request(Word verb, Word a, Word b, Space&, Site performed);
// A private transition accepts either a pure result or a performed reply.
Word transition(P fn, Word state, Word input, Space&, Site performed);
} // namespace hap::rt::transient
