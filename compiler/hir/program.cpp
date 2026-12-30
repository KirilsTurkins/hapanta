#include "hir/bind.hpp"

#include "hir/verify.hpp"
#include "semantics/binding.hpp"

#include <algorithm>

namespace hap::hir {
namespace {
uint32_t count(const E& x) {
    if (!x)
        return 0;
    uint32_t result = 1;
    for (const auto& operand : x->args)
        result += count(operand);
    return result;
}
uint32_t count(const Block& block) {
    uint32_t result = 0;
    for (const auto& s : block)
        result += 2 + count(s.left) + count(s.right) + count(s.value) + count(s.body);
    return result;
}
} // namespace
Program::Program(Modules modules, Bindings links, Access access, uint32_t sites)
    : modules_(std::move(modules)), bindings_(std::move(links)), access_(std::move(access)), sites_(sites) {}

bool Program::entry() const {
    return std::ranges::any_of(modules_.back().body, [](const Stmt& s) {
        return s.kind == Statement::equation && s.name == "Main" && s.shared && s.effect;
    });
}
Program detail::Binder::checked(Modules modules) {
    if (modules.empty())
        throw std::invalid_argument("missing application module");
    uint32_t sites = 0;
    for (const auto& unit : modules)
        sites += count(unit.body);
    auto facts = sem::resolve(modules, sites);
    Program result(std::move(modules), std::move(facts.bindings), std::move(facts.access), sites);
    result.providers_ = std::move(facts.providers);
    return result;
}

Program admit(Unchecked input, const Authority& authority) {
    validate(input.modules);
    authority.authenticate(input.modules);
    auto result = detail::Binder::checked(std::move(input.modules));
    if (result.bindings() != input.claimed)
        throw std::invalid_argument("release binding, capture or contract does not match its scope");
    result.published_ = true;
    return result;
}
} // namespace hap::hir
