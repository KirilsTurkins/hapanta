#include "core/value.hpp"
#include "core/shared.hpp"
#include "common/form_info.hpp"

namespace hap::rt {
namespace {
// A concrete row holds a form as data. Keep the ordinal alongside it,
// since patterns may have different fields and ranks. No user expression
// is evaluated to inspect a branch, a closure or an opaque value.
V choices(const V& x) {
    Cells rows;
    if (x.kind == Kind::alternative) {
        auto type = element_form(x);
        if (type.payload)
            for (const auto& pattern : type.get<Cells>())
                rows.push_back(record({{"index", natural(rows.size())}, {"pattern", pattern}}));
    }
    const auto n = rows.size();
    return stored(Kind::alternative, std::move(rows), vector_shape(n), form(Kind::alternative));
}

V inspect(const V& x, FormPart part) {
    const auto rank = x.shape.size();
    switch (part) {
    case FormPart::kind: {
        static const auto names = [] {
            Cells values;
            for (unsigned i = 0; i <= static_cast<unsigned>(Kind::opaque); ++i)
                values.push_back(text(spelling(static_cast<Kind>(i))));
            return values;
        }();
        return names.at(static_cast<size_t>(x.kind));
    }
    case FormPart::form:
        return flag(x.form);
    case FormPart::rank:
        return natural(rank);
    case FormPart::shape: {
        Numbers sizes;
        sizes.reserve(rank);
        for (const auto& axis : x.shape)
            sizes.push_back(axis.length == unknown ? Exact(-1) : Exact(Integer::natural(axis.length)));
        return stored(Kind::integer, std::move(sizes), vector_shape(rank));
    }
    case FormPart::variables: {
        Strings vars;
        vars.reserve(rank);
        for (const auto& axis : x.shape)
            vars.push_back(axis.variable);
        return stored(Kind::text, std::move(vars), vector_shape(rank));
    }
    case FormPart::element:
        return element_form(x);
    case FormPart::cell: {
        auto type = describe_value(x);
        if (rank)
            type.shape.erase(type.shape.begin());
        return type;
    }
    case FormPart::choices:
        return choices(x);
    case FormPart::shareable:
        return flag(publication_data(x));
    default:
        throw std::logic_error("unknown form attribute");
    }
}
} // namespace

HAP_ENTRY P hp_form_info(P, P data, P, Site site) {
    return result(site, [&] {
        Fields fields;
        for (size_t i = 0; i < form_fields.size(); ++i)
            fields.emplace(form_fields[i], inspect(*data, static_cast<FormPart>(i)));
        return record(std::move(fields));
    });
}
HAP_ENTRY P hp_form_part(P, P data, FormPart part, Site site) {
    return result(site, [&] { return inspect(*data, part); });
}
} // namespace hap::rt
