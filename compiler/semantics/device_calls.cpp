#include "semantics/lower.hpp"
#include "common/literal.hpp"

#include <algorithm>

namespace hap::sem {
namespace {
// The fast path must not discard an intermediate form, cell or result
// check. Admit only an unconstrained name, a scalar element type or the
// exact, positional four-byte pixel that the runtime checks as a unit.
bool cell(const E& form, gpu::Lane lane) {
    if (!form)
        return false;
    if (lane != gpu::Lane::rgba)
        return form->kind == Syntax::name && form->text == gpu::kind(lane);
    return form->kind == Syntax::bracket && form->args.size() == 2 && form->labels.size() == 1 &&
           form->labels.front().empty() && form->args[0]->kind == Syntax::name &&
           form->args[0]->text == "u8" && form->args[1]->kind == Syntax::number && form->args[1]->text == "4";
}

bool accepts(const E& arg, gpu::Lane lane) {
    if (calls(arg, "∷"))
        return arg->args[1] && arg->args[1]->kind == Syntax::name && cell(arg->args[2], lane);
    return arg && arg->kind == Syntax::name && lane != gpu::Lane::rgba;
}

bool composable(const Binding& binding, const Stmt* result_law, std::span<const gpu::Map> variants) {
    if (!binding.equation || !binding.equation->gpu || binding.effect || (binding.contract && !result_law) ||
        (result_law && (!calls(binding.equation->right, "∷") ||
                        (binding.equation->left && !calls(binding.equation->left, "∷")))))
        return false;
    return std::ranges::all_of(variants, [&](const gpu::Map& map) {
        const auto& left = binding.equation->left;
        return map.arity == (left ? 2 : 1) && accepts(binding.equation->right, map.lane) &&
               (!left || accepts(left, map.lane)) && (!result_law || cell(result_law->value, map.lane));
    });
}
} // namespace

void Builder::attach_device(Binding& fn_value, const std::vector<gpu::Map>& variants, const Span& at,
                            const Stmt* result_law) {
    auto& devices = c.program.devices;
    auto it = std::ranges::find(devices, variants, &gpu::Kernel::variants);
    if (it == devices.end()) {
        devices.push_back({c.fresh("gpu"), variants});
        it = devices.end() - 1;
    }
    if (composable(fn_value, result_law, variants))
        fn_value.device_kernel = static_cast<size_t>(it - devices.begin());
    fn_value.id = call("device_rule", at, fn_value.arg(), Arg::addr(it->symbol)).id;
    // Keep the CPU specialization as the fallback behind the ordinary
    // rule dispatcher. Direct-call rewrites would otherwise bypass it.
    fn_value.body_index = unknown;
    fn_value.map.clear();
    fn_value.byte_table = unknown;
}

// Only HIR access slots can identify the exact lexical callable here.
// Looking up its spelling would confuse overloads, shadowing and imports.
// This is a read-only probe. The ordinary lowering still checks each call
// and builds the complete CPU fallback, including all captures.
const gpu::Map* Builder::device_callee(const E& verb, gpu::Lane lane, size_t arity, const Stmt* owner) const {
    if (!c.options.optimize || !c.options.bound || !verb)
        return nullptr;
    if (owner && (owner->effect || owner->name == verb->text || !accepts(owner->right, lane) ||
                  (owner->left && !accepts(owner->left, lane))))
        return nullptr;
    const auto* read = bound(verb);
    if (!read || !read->target.value)
        return nullptr;
    for (auto* env = this; env; env = env->parent) {
        if (read->target.value == env->self_origin)
            return nullptr;
        const auto slot = env->slots.find(read->target.value);
        if (slot == env->slots.end())
            continue;
        const auto* binding = slot->second;
        if (!binding->verb() || binding->device_kernel >= c.program.devices.size())
            return nullptr;
        const auto& variants = c.program.devices[binding->device_kernel].variants;
        const auto it = std::ranges::find(variants, lane, &gpu::Map::lane);
        return it != variants.end() && it->arity == arity ? &*it : nullptr;
    }
    return nullptr;
}
} // namespace hap::sem
