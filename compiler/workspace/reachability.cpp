#include "workspace/reachability.hpp"

#include <algorithm>
#include <map>
#include <string_view>

namespace hap::workspace {
namespace {
// Local declarations take effect in source order. The initializer can
// still read an outer definition with the same spelling. A nested verb
// sees its own name recursively, and its locals end with its body.
struct Reads {
    std::set<std::string> names;
    std::vector<std::string_view> local;

    void expression(const E& x) {
        if (!x)
            return;
        if (x->kind == Syntax::name && std::ranges::find(local, x->text) == local.end())
            names.insert(x->text);
        for (const auto& part : x->args)
            expression(part);
    }

    // Both annotations are evaluated in the enclosing scope before any
    // arguments are available. Keep reads of form aliases, computed
    // lengths and selectors, including names used in a bracket.
    void pattern(const E& p, std::vector<std::string_view>& bound) {
        if (!p)
            return;
        if (p->kind == Syntax::name || p->kind == Syntax::residual || p->kind == Syntax::form_parameter) {
            if (p->text != "true" && p->text != "false")
                bound.push_back(p->text);
        } else if (p->kind == Syntax::record) {
            for (const auto& field : p->args)
                pattern(field, bound);
        } else if (p->kind == Syntax::call && p->args.size() == 3 && p->args[0]->text == "∷" && p->args[1] &&
                   p->args[1]->kind == Syntax::name) {
            expression(p->args[2]);
            bound.push_back(p->args[1]->text);
        } else
            expression(p);
    }

    void statement(const Stmt& s) {
        const auto mark = local.size();
        if (s.kind == Statement::equation) {
            std::vector<std::string_view> parameters;
            pattern(s.left, parameters);
            pattern(s.right, parameters);
            local.push_back(s.name);
            local.insert(local.end(), parameters.begin(), parameters.end());
        } else if (s.kind != Statement::bind_tag) {
            expression(s.left);
            expression(s.right);
        }
        expression(s.value);
        for (const auto& child : s.body) {
            statement(child);
            if (child.kind == Statement::definition || child.kind == Statement::equation)
                local.push_back(child.name);
            else if (child.kind == Statement::bind_tag)
                pattern(child.left, local);
        }
        local.resize(mark);
    }
};

std::string declaration(const Stmt& s) {
    if (s.kind == Statement::law && s.left && s.left->kind == Syntax::call)
        return qualified_name(s.left->args[0]);
    if (s.kind == Statement::equation || s.kind == Statement::definition)
        return s.name;
    return {};
}
} // namespace

std::set<std::string> module_reads(const Stmt& statement) {
    Reads reads;
    reads.statement(statement);
    return std::move(reads.names);
}

void prune_import(SourceUnit& unit, const std::set<std::string>& requested) {
    // All laws and overloads for one name travel together. Index once
    // and scan each reachable statement once, even for long chains or
    // shared helpers. Imported modules have no effectful initializers.
    struct Family {
        bool live = false;
        std::vector<const Stmt*> members;
    };
    std::map<std::string, Family> families;
    std::vector<const Stmt*> work;
    for (const auto& s : unit.body)
        if (auto key = declaration(s); !key.empty())
            families[key].members.push_back(&s);
    auto need = [&](const std::string& name) {
        auto it = families.find(name);
        if (it == families.end() || it->second.live)
            return;
        auto& family = it->second;
        family.live = true;
        work.insert(work.end(), family.members.begin(), family.members.end());
    };
    for (const auto& s : unit.body)
        if (s.shared && requested.contains(unit.module + "." + s.name))
            need(s.name);
    while (!work.empty()) {
        const auto* current = work.back();
        work.pop_back();
        for (const auto& name : module_reads(*current))
            need(name);
    }
    // Erase only after following every edge. No expression or snapshot
    // is modified, and retained statements keep their original order.
    std::erase_if(unit.body, [&](const Stmt& s) {
        if (s.kind != Statement::law && s.kind != Statement::definition && s.kind != Statement::equation)
            return false;
        auto it = families.find(declaration(s));
        return it == families.end() || !it->second.live;
    });
}
} // namespace hap::workspace
