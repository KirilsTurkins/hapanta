#include "hir/terms.hpp"

namespace hap {
std::string qualified_name(const E& x) {
    if (!x)
        return {};
    if (x->kind == Syntax::name)
        return x->text;
    if (x->kind != Syntax::field)
        return {};
    const auto base = qualified_name(x->args.front());
    if (base.empty())
        return {};
    return base + "." + x->text;
}

std::string fault_site(const E& x) {
    auto site = x->at.location();
    if (!x->at.file.empty())
        site += "  " + render(x);
    return site;
}

static std::string render_body(const E& x) {
    if (!x)
        return {};
    auto child = [&](size_t i) { return render(x->args.at(i)); };
    switch (x->kind) {
    case Syntax::form_parameter:
        return "∷" + x->text;
    case Syntax::call:
        return (x->args[1] ? child(1) + " " : "") + child(0) + " " + child(2);
    case Syntax::field:
        return child(0) + "." + x->text;
    case Syntax::dynamic_field:
        return child(0) + ".(" + child(1) + ")";
    case Syntax::named_item:
        return "(" + child(0) + "):" + child(1);
    case Syntax::modifier:
        return child(0) + x->text + (x->args.size() > 1 ? child(1) : "");
    case Syntax::text:
        return "\"" + x->text + "\"";
    case Syntax::lambda:
        return "{" + child(0) + "}";
    case Syntax::computed_record:
    case Syntax::bracket:
    case Syntax::record:
    case Syntax::stack:
    case Syntax::strand: {
        const bool sub = x->kind == Syntax::bracket;
        const bool rec = x->kind == Syntax::record || x->kind == Syntax::computed_record;
        const bool strand = x->kind == Syntax::strand;
        std::string s = sub ? child(0) + "[" : rec ? "⟨" : strand ? "" : "[";
        for (size_t i = sub; i < x->args.size(); ++i) {
            if (i > size_t(sub))
                s += strand ? "‿" : rec || sub ? "," : "⋄";
            if ((sub || rec) && !x->labels[i - sub].empty())
                s += x->labels[i - sub] + ":";
            s += child(i);
        }
        return s + (rec ? "⟩" : strand ? "" : "]");
    }
    default:
        return x->text;
    }
}
std::string render(const E& x) {
    auto result = render_body(x);
    return x && x->gpu ? "▦(" + result + ")" : result;
}
} // namespace hap
