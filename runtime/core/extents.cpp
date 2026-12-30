#include "core/slice.hpp"

namespace hap::rt {
namespace {
// A binding environment is ordinary immutable data. In particular no
// failed branch can leave constraints in a later, independent match.
Constraints seed_constraints(P bindings) {
    if (!bindings)
        return {};
    if (bindings->form || !bindings->scalar() ||
        (bindings->kind != Kind::unit && bindings->kind != Kind::record))
        throw std::invalid_argument("expected a dimension record before ⊩");
    if (bindings->kind == Kind::unit)
        return {};
    Constraints result(std::in_place);
    for (const auto& [key, value] : bindings->get<Fields>()) {
        uint64_t n;
        if (value.form || !value.scalar() || value.kind != Kind::integer ||
            !elements<Exact>(value).front().n.fits_unsigned(n) || n >= unknown)
            throw std::invalid_argument("expected a nonnegative dimension in " + key);
        result->emplace_hint(result->end(), key, size_t(n));
    }
    return result;
}
} // namespace

HAP_ENTRY P hp_bind_extents(P bindings, P pair, P, Site site) {
    return result(site, [&] {
        auto trial = seed_constraints(bindings);
        if (!pair->scalar() || pair->kind != Kind::record)
            throw std::invalid_argument("expected ⟨value, pattern⟩ after ⊩");
        const auto& fields = pair->get<Fields>();
        const auto input = fields.find("value"), pattern = fields.find("pattern");
        if (fields.size() != 2 || input == fields.end() || pattern == fields.end())
            throw std::invalid_argument("expected ⟨value, pattern⟩ after ⊩");
        bool valid;
        try {
            valid = conforms(input->second, pattern->second, trial);
        } catch (const std::invalid_argument&) {
            // Fixed and repeated extent disagreement is a normal rejection.
            valid = false;
        }
        if (!valid)
            return tag("mismatch", unit());
        Fields bound;
        if (trial)
            for (const auto& [key, length] : *trial)
                bound.emplace(key, natural(length));
        return tag("bound", record(std::move(bound)));
    });
}
} // namespace hap::rt
