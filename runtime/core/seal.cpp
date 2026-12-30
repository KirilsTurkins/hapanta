#include "core/seal.hpp"

namespace hap::rt {
namespace {
// Identity belongs to a single module declaration. The public form holds
// only its diagnostic name and identity. Possession of that form never
// confers the right to create a value or read its representation.
struct Name final : Opaque {
    std::string label;
    explicit Name(const char* text) : label(text) {}
};
struct Key final : Opaque {
    V pattern, nominal;
    Key(const V& representation, const char* name) : pattern(representation), nominal(nominal_form(name)) {}
};
struct Sealed final : Opaque {
    V data;
    explicit Sealed(const V& value) : data(value) {}
};
const Key& key(const V& v) {
    auto k = v.kind == Kind::opaque && !v.form && v.scalar()
                 ? dynamic_cast<const Key*>(v.get<Resource>().get())
                 : nullptr;
    if (!k)
        throw std::invalid_argument("expected a seal key");
    return *k;
}
} // namespace

V nominal_form(const char* name) {
    auto result = stored(Kind::opaque, Resource(std::make_shared<Name>(name)));
    result.form = true;
    return result;
}
const V& revision_form() {
    static const V type = nominal_form("revision");
    return type;
}

P sealed_data(const V& v) {
    auto item = v.kind == Kind::opaque && v.scalar() && !v.form
                    ? dynamic_cast<const Sealed*>(v.get<Resource>().get())
                    : nullptr;
    return item ? &item->data : nullptr;
}

V opaque_element(const V& v) {
    // All ordinary runtime handles still share the generic resource form.
    if (v.payload && v.payload->element().kind == Kind::opaque)
        return v.payload->element();
    return form(Kind::opaque);
}
std::string opaque_name(const V& v) {
    if (v.form && v.payload) {
        auto n = dynamic_cast<const Name*>(v.get<Resource>().get());
        if (n)
            return "⍠ " + n->label;
    }
    return spelling(Kind::opaque);
}

HAP_ENTRY P hp_seal(P, P pattern, Site name, Site site) {
    return result(site, [&] {
        if (!pattern->form)
            throw std::invalid_argument("⍠ requires a representation form");
        return stored(Kind::opaque, Resource(std::make_shared<Key>(*pattern, name)));
    });
}
HAP_ENTRY P hp_seal_box(P a, P b, P, Site site) {
    return result(site, [&] {
        auto& k = key(*a);
        check_form(*b, k.pattern);
        if (b->form)
            return k.nominal;
        return stored(Kind::opaque, Resource(std::make_shared<Sealed>(*b)), {}, k.nominal);
    });
}
const V& open_sealed(const V& owner, const V& data) {
    auto& k = key(owner);
    if (data.kind != Kind::opaque || !data.scalar() || element_form(data).payload != k.nominal.payload)
        throw std::invalid_argument("value belongs to a different seal");
    if (data.form)
        return k.pattern;
    return dynamic_cast<const Sealed&>(*data.get<Resource>()).data;
}
HAP_ENTRY P hp_seal_open(P a, P b, P, Site site) {
    return result(site, [&] { return open_sealed(*a, *b); });
}
} // namespace hap::rt
