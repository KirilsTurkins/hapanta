#include "release/project.hpp"

#include "hir/verify.hpp"
#include "common/standard.hpp"

#include <set>

namespace hap::release {
namespace {
bool intrinsic(std::string_view name) {
    return name.empty() || name == "_" || name == "⍺" || name == "⍵" || name == "true" || name == "false" ||
           builtin_form(name);
}
bool seal(const Stmt& s) {
    const auto& v = s.value;
    return s.kind == Statement::definition && v && v->kind == Syntax::call && !v->args[1] &&
           v->args[0]->kind == Syntax::primitive && v->args[0]->text == "⍠";
}

class Projection {
    const hir::Program& program;
    const hir::Module* module{};
    SourceMap* map;
    std::set<std::string_view> visible;
    std::map<std::string_view, hir::NameId> names;
    std::vector<bool> axes;

    Span site(const Span& in, std::string_view name = {}) const {
        if (map && !in.file.empty())
            map->push_back({in, std::string(name)});
        Span out;
        out.site = in.site;
        return out;
    }

    // Intern spellings in traversal order. The binding table distinguishes
    // shadowed variables, recursive groups and aliases of the same value.
    // Repeated symbolic extents must retain the same key across a law and
    // its equations, even where an input form is reached through an alias.
    std::string key(const std::string& original) {
        if (module->standard() || intrinsic(original) || visible.contains(original))
            return original;
        const auto next = static_cast<uint32_t>(names.size() + 1);
        return names.try_emplace(original, hir::NameId{next, verb_name(original, {})}).first->second.key();
    }

    E term(const E& in, bool qualified = false, bool bare_axis = false) {
        if (!in)
            return {};
        auto x = std::make_shared<Expr>(*in);
        const auto kind = x->kind;
        const bool name = kind == Syntax::name || kind == Syntax::form_parameter || kind == Syntax::residual;
        x->at = site(in->at, name ? in->text : std::string_view{});
        if (!qualified && kind == Syntax::field) {
            const auto path = qualified_name(in);
            qualified = module->imports.contains(path) || standard::lookup(path);
        }
        if (name && !qualified && !axes.at(x->at.site.value) && !bare_axis)
            x->text = key(in->text);
        for (size_t i = 0; i < in->args.size(); ++i) {
            const auto& child = in->args[i];
            // The input side of a law is compared structurally and is
            // never executed. Its unlabelled dimension denotes an axis.
            const bool axis = kind == Syntax::bracket && i && in->labels[i - 1].empty() &&
                              child->kind == Syntax::name && !program.access().lookup(child->at.site);
            x->args[i] = term(child, qualified, axis);
        }
        return x;
    }

    Block block(const Block& in) {
        Block out;
        out.reserve(in.size());
        for (const auto& s : in) {
            Stmt t;
            t.kind = s.kind;
            t.at = site(s.at);
            t.name = key(s.name);
            t.name_at = site(s.name_at, s.name);
            t.shared = s.shared;
            t.effect = s.effect;
            t.gpu = s.gpu;
            t.left = term(s.left);
            t.right = term(s.right);
            t.value = term(s.value);
            t.body = block(s.body);
            out.push_back(std::move(t));
        }
        return out;
    }

  public:
    Projection(const hir::Program& in, SourceMap* locations)
        : program(in), map(locations), axes(size_t(in.sites()) + 1) {
        for (const auto& link : in.bindings().links)
            if (link.edge == hir::Edge::axis)
                axes.at(link.at.value) = true;
    }

    hir::Unchecked detach() {
        hir::Unchecked graph;
        graph.claimed = program.bindings();
        for (const auto& m : program.modules()) {
            module = &m;
            visible.clear();
            for (const auto& s : m.body)
                if (s.shared || seal(s))
                    visible.emplace(s.name);
            auto id = m.module;
            if (id.starts_with("$file/"))
                id = &m == &program.modules().back() ? "$file/application"
                                                     : "$file/" + std::to_string(graph.modules.size());
            graph.modules.push_back({block(m.body), id, m.imports, m.version});
        }
        return graph;
    }
};
} // namespace
hir::Program project(const hir::Program& source, const hir::Authority& authority, SourceMap* map) {
    if (source.published())
        throw std::invalid_argument("expected a developer graph for publication");
    if (map)
        map->clear();
    return hir::admit(Projection(source, map).detach(), authority);
}
} // namespace hap::release
