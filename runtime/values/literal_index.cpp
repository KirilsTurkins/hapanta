#include "common/literal_index.hpp"
#include "core/algorithm.hpp"
#include "values/entry.hpp"
#include "values/space.hpp"

namespace hap::rt {
HAP_ENTRY P hp_extend(P, P, P, Site);
HAP_ENTRY P hp_extend_indexed(P first, P next, const LiteralIndex* index, Site site) {
    // Preserve the usual copy-on-write and last-use rules. Any further
    // extension invalidates the index on the new equation list.
    auto result = hp_extend(first, next, nullptr, site);
    auto& fn = *result->get<Closure>();
    if (fn.rules.size() == index->count)
        fn.literals = index;
    return result;
}

namespace transient {
namespace {
template <class Confirm> const Rule* lookup(const Callable& fn, uint64_t key, Confirm confirm) {
    const auto& index = *fn.literals;
    const auto data = reinterpret_cast<const uint8_t*>(&index) + sizeof(index);
    unsigned slot = index.bucket(key);
    for (unsigned i = 0; i < index.probes; ++i) {
        uint16_t ordinal;
        std::memcpy(&ordinal, data + slot * sizeof(ordinal), sizeof(ordinal));
        if (!ordinal)
            break;
        const auto& rule = fn.rules[ordinal - 1];
        if (confirm(rule.right))
            return &rule;
        slot = (slot + 1) & index.mask;
    }
    return nullptr;
}
} // namespace
const Rule* indexed_literal(const Callable& fn, Word input) {
    // The projected bytes only choose candidates. Check the complete
    // key against the live rule before selecting its body and captures.
    if (fn.literals->flags & LiteralIndex::text) {
        std::string_view value;
        if (!text_span(input, value))
            return nullptr;
        return lookup(fn, fn.literals->token(value),
                      [&](const V& key) { return value == key.get<Strings>()[0]; });
    }
    const auto value = scalar(input);
    return lookup(fn, value, [&](const V& key) { return scalar(borrow(&key)) == value; });
}
} // namespace transient
} // namespace hap::rt
