#include "semantics/lower.hpp"
#include "transform/bytes.hpp"
#include "transform/optimize.hpp"
#include "transform/recurrence.hpp"

namespace hap::sem {
namespace {
// Load installed equations with the same names, bindings and restrictions
// as an application. Only a proved self-contained cell may enter the object.
// Never recognize a library call by spelling alone.
using Units = hir::Modules;
std::optional<ir::Function> export_body(const Units& units, const Stmt& s) {
    Options options;
    options.mode = Mode::check;
    Compiler c{options, {}, 0, {}, {}};
    Builder entry(c);
    for (const auto& u : units)
        if (&u != &units.back())
            entry.unit(u, false, units);
    const auto first = c.program.functions.size();
    const auto& root = units.back();
    hir::Module candidate{{s}, root.module, root.imports, root.version};
    entry.unit(candidate, true, units);
    if (c.program.functions.size() != first + 1)
        return {};
    return std::move(c.program.functions.back());
}

std::optional<ir::ByteMap> byte_export(const Units& units, const Stmt& s) {
    if (!transform::byte_cell(s))
        return {};
    if (auto body = export_body(units, s))
        return transform::typed_byte_map(s, *body);
    return {};
}

std::optional<ir::Recurrence> step_export(const Units& units, const Stmt& s,
                                          const transform::Definitions& defs) {
    auto state = transform::scalar_parameter(s.left);
    auto input = transform::scalar_parameter(s.right, true);
    if (!scalar_width(state) || !scalar_width(input) || !s.value || s.value->kind != Syntax::call)
        return {};
    const auto& call = s.value->args;
    const auto& reducer = call[0];
    if (reducer->kind != Syntax::modifier || !reducer->labels.empty() ||
        (reducer->text != "/" && reducer->text != "\\") || reducer->args[0]->kind != Syntax::name ||
        !call[1] || call[1]->kind != Syntax::name || call[2]->kind != Syntax::name ||
        call[1]->text != s.left->args[1]->text || call[2]->text != s.right->args[1]->text ||
        call[1]->text == call[2]->text)
        return {};
    auto found = defs.find(reducer->args[0]->text);
    if (found == defs.end() || found->second == &s)
        return {};
    const auto& step = *found->second;
    if (transform::scalar_parameter(step.left) != state || transform::scalar_parameter(step.right) != input)
        return {};
    if (auto body = export_body(units, step))
        return transform::recurrence(step, *body, reducer->text == "\\");
    return {};
}
} // namespace

ir::Program exports(const hir::Modules& units, bool optimize) {
    if (units.empty())
        throw std::invalid_argument("missing kernel source");
    const auto& block = units.back().body;
    transform::Definitions defs;
    for (const auto& stmt : block) {
        if (stmt.kind != Statement::equation || stmt.effect)
            fail(stmt.at, "kernel object mode accepts only pure equations");
        if (!defs.emplace(stmt.name, &stmt).second)
            fail(stmt.at, "duplicate kernel " + stmt.name);
    }
    // An imported record helper must be a unique, public, uncontracted
    // equation. Only the closed record proof can use this alias. It
    // admits no external captures or calls in the selected expression.
    for (const auto& [alias, target] : units.back().imports) {
        const Stmt* unique = nullptr;
        bool ambiguous = false;
        for (const auto& s : units.at(target.owner.index).body) {
            if (s.name != target.member)
                continue;
            if (unique || !s.shared || s.kind != Statement::equation || s.effect)
                ambiguous = true;
            unique = &s;
        }
        if (unique && !ambiguous)
            defs.emplace(alias, unique);
    }
    ir::Program out;
    for (const auto& s : block) {
        if (!s.shared)
            continue;
        auto name = "hapanta_" + s.name;
        if (auto bytes = byte_export(units, s)) {
            bytes->symbol = std::move(name);
            bytes->visible = true;
            out.byte_maps.push_back(std::move(*bytes));
            continue;
        }
        if (auto step = step_export(units, s, defs)) {
            step->symbol = std::move(name);
            step->visible = true;
            out.recurrences.push_back(std::move(*step));
            continue;
        }
        auto k = transform::specialize(s, defs, std::move(name), true, optimize);
        if (!k)
            fail(s.at, "cannot export this expression as a dense native kernel");
        transform::arithmetic(*k, optimize);
        out.kernels.push_back(std::move(*k));
    }
    if (out.kernels.empty() && out.byte_maps.empty() && out.recurrences.empty())
        throw std::runtime_error("no shared kernels, use ⇐ on a supported equation");
    ir::verify(out);
    return out;
}
} // namespace hap::sem
