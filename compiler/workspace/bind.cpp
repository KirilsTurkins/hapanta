#include "workspace/bind.hpp"

#include "hir/bind.hpp"
#include "workspace/reachability.hpp"

#include <algorithm>
#include <set>

namespace hap::workspace {
namespace {
using Names = std::set<std::string>;
void references(const E& x, Names& names) {
    if (!x)
        return;
    if (x->kind == Syntax::field) {
        auto qualified = qualified_name(x);
        if (!qualified.empty())
            names.insert(std::move(qualified));
    }
    for (const auto& item : x->args)
        references(item, names);
}
void references(const Block& block, Names& names) {
    for (const auto& s : block) {
        references(s.left, names);
        references(s.right, names);
        references(s.value, names);
        references(s.body, names);
    }
}

// Imported tests and references made only by tests are not part of an
// application. Repeat closure selection before losing the source aliases.
void close(std::vector<SourceUnit>& input) {
    Names needed;
    for (auto it = input.rbegin(); it != input.rend(); ++it) {
        auto& unit = *it;
        std::erase_if(unit.body, [](const Stmt& s) { return s.kind == Statement::test; });
        if (it != input.rbegin())
            prune_import(unit, needed);
        Names used;
        references(unit.body, used);
        std::erase_if(unit.aliases, [&](const auto& item) { return !used.contains(item.first); });
        for (const auto& [alias, target] : unit.aliases)
            needed.insert(target);
    }
    const auto root = input.back().module;
    std::erase_if(input, [&](const SourceUnit& unit) { return unit.module != root && unit.body.empty(); });
}

class Detach {
    uint32_t count = 0;
    void site(Span& at) {
        if (count == UINT32_MAX)
            throw std::invalid_argument("too many operations in application");
        at.site = {++count};
    }
    E term(const E& x) {
        if (!x)
            return {};
        auto result = std::make_shared<Expr>(*x);
        site(result->at);
        for (auto& child : result->args)
            child = term(child);
        return result;
    }

  public:
    void block(Block& body) {
        for (auto& s : body) {
            site(s.at);
            site(s.name_at);
            s.left = term(s.left);
            s.right = term(s.right);
            s.value = term(s.value);
            block(s.body);
        }
    }
};
} // namespace

hir::Modules detach(std::vector<SourceUnit> input, bool application) {
    if (input.empty())
        throw std::invalid_argument("missing application module");
    if (application)
        close(input);
    hir::Modules result;
    std::map<std::string, hir::ModuleId, std::less<>> index;
    Detach copy;
    for (auto& source : input) {
        hir::Module unit{std::move(source.body), std::move(source.module), {}, std::move(source.version)};
        for (const auto& [alias, key] : source.aliases) {
            const auto dot = key.rfind('.');
            const auto owner = index.find(key.substr(0, dot));
            if (owner == index.end() || dot == key.npos)
                throw std::invalid_argument("unresolved module link " + alias);
            unit.imports.emplace(alias, hir::Export{owner->second, key.substr(dot + 1)});
        }
        if (!index.emplace(unit.module, hir::ModuleId{static_cast<uint32_t>(result.size())}).second)
            throw std::invalid_argument("ambiguous module identity " + unit.module);
        copy.block(unit.body);
        result.push_back(std::move(unit));
    }
    return result;
}
hir::Program bind(std::vector<SourceUnit> input) {
    return hir::detail::Binder::checked(detach(std::move(input), true));
}
} // namespace hap::workspace
