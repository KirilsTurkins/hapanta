#include "analysis/index.hpp"

#include <algorithm>
#include <limits>

namespace hap::analysis {
const Reference* Document::reference(unsigned line, unsigned column) const {
    const auto key = std::pair{line, column};
    const auto where = [](const Reference& r) { return std::pair{r.at.line, r.at.column}; };
    const auto found = std::ranges::lower_bound(references, key, {}, where);
    return found == references.end() || where(*found) != key ? nullptr : &*found;
}
std::vector<const Symbol*> Document::definitions(const Reference& ref) const {
    const auto& key = symbols.at(ref.symbol).key;
    std::vector<const Symbol*> result;
    for (const auto& symbol : symbols)
        if (symbol.key == key)
            result.push_back(&symbol);
    return result;
}

Index::Id Index::add(Symbol symbol) {
    if (doc.symbols.size() >= std::numeric_limits<Id>::max())
        throw std::length_error("too many source bindings");
    const auto id = Id(doc.symbols.size() + 1);
    const auto& at = symbol.at;
    if (symbol.key.empty())
        symbol.key = at.location();
    if (symbol.role != Role::module)
        names.emplace(Site{at.file, at.line, at.column}, id);
    if (at.file == doc.file)
        record(id, at, true);
    doc.symbols.push_back(std::move(symbol));
    return id;
}
Index::Id Index::find(const Span& at) const {
    auto it = names.find({at.file, at.line, at.column});
    return it == names.end() ? 0 : it->second;
}
void Index::record(Id id, const Span& at, bool declaration) {
    if (id && at.file == doc.file)
        occurrences.try_emplace({at.line, at.column}, Reference{at.position(), id - 1, declaration});
}
Index::Id Index::declare(std::string_view name, const Span& at, sem::Facts facts, Id previous) {
    const auto id = find(at);
    if (!id)
        return 0;
    auto& symbol = doc.symbols[id - 1];
    if (symbol.name != name)
        return 0; // implicit parameters and synthetic bindings have no source token
    symbol.type = facts.type;
    if (facts.shape)
        symbol.shape = *facts.shape;
    symbol.form = facts.form;
    symbol.effect = facts.effect;
    if (previous)
        symbol.key = doc.symbols[previous - 1].key;
    return previous ? previous : id;
}
void Index::read(Id id, const Span& at) {
    record(id, at, false);
}

void Index::development(const std::map<std::string, Span>& available) {
    if (!launch_parameter)
        return;
    for (const auto& [name, at] : available) {
        const auto first = at.position();
        Position end{first.line, first.column + scalar_width(name), first.utf16_column + utf16_width(name)};
        grants.emplace(name, add({name,
                                  {},
                                  "Development host grant " + name,
                                  {},
                                  Role::grant,
                                  at,
                                  first,
                                  end,
                                  1,
                                  UINT32_MAX,
                                  0}));
    }
}

void Index::paths(const E& x, Id owner) {
    if (!x)
        return;
    if (x->kind == Syntax::field) {
        const auto& base = x->args[0];
        if (base->kind == Syntax::name && launch_parameter) {
            // A nested equation may shadow the entry parameter. Only
            // the actual semantic read can designate a launch grant.
            auto use = occurrences.find({base->at.line, base->at.column});
            if (use != occurrences.end() && use->second.symbol + 1 == launch_parameter)
                if (auto grant = grants.find(x->text); grant != grants.end())
                    read(grant->second, x->at);
        }
        // Recursion visits each selection once, regardless of how many
        // directory components precede the imported verb.
        if (auto alias = doc.aliases.find(qualified_name(x));
            alias != doc.aliases.end() && !alias->second.empty()) {
            if (auto id = exports.find(alias->second); id != exports.end())
                read(id->second, x->at);
        }
    }
    for (const auto& child : x->args)
        paths(child, owner);
    if (!owner || x->kind != Syntax::call)
        return;
    const auto& verb = x->args[0];
    if (verb->kind != Syntax::name && verb->kind != Syntax::field)
        return;
    // Only the resolved binding proves a direct target. Passing a verb
    // as a value, a derived verb or invoking a parameter is not an edge.
    const auto use = occurrences.find({verb->at.line, verb->at.column});
    if (use == occurrences.end() || use->second.declaration)
        return;
    const auto& ref = use->second;
    if (doc.symbols.at(ref.symbol).role == Role::equation)
        doc.calls.push_back({ref.at, owner - 1, ref.symbol, x->args[1] ? 2u : 1u});
}
void Index::paths(const Block& block, Id owner) {
    for (const auto& s : block) {
        const auto body = s.kind == Statement::equation ? find(s.name_at) : owner;
        paths(s.left, s.kind == Statement::guard ? body : 0);
        paths(s.right, 0);
        paths(s.value, body);
        paths(s.body, body);
    }
}
void Index::finish(const Block& root) {
    paths(root, 0);
    std::ranges::sort(doc.calls, {},
                      [](const Call& call) { return Coordinate{call.at.line, call.at.column}; });
    for (auto& [_, key] : doc.aliases) {
        const auto found = exports.find(key);
        key = found == exports.end() ? std::string{} : doc.symbols[found->second - 1].key;
    }
    doc.references.reserve(occurrences.size());
    for (const auto& [_, ref] : occurrences)
        doc.references.push_back(ref);
}
} // namespace hap::analysis
