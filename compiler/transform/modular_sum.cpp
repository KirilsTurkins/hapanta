#include "ir/specialization.hpp"
#include "transform/flow.hpp"

namespace hap::transform {
namespace {
using namespace flow;
struct Term {
    Edge count;
    int64_t a = 0, b = 0;
};

// Prove that the operands are exact integers throughout. A checked
// conversion, even of the step, would require a separate fault proof.
struct Affine {
    std::map<Id, Term> terms;
    std::optional<Term> build(Edge edge) {
        if (auto it = terms.find(edge.id); it != terms.end())
            return it->second;
        auto found = compute(edge);
        if (found && found->a >= INT32_MIN && found->a <= INT32_MAX && found->b >= INT32_MIN &&
            found->b <= INT32_MAX) {
            terms.emplace(edge.id, *found);
            return found;
        }
        return {};
    }
    std::optional<Term> compute(Edge e) {
        if (auto n = integer(e.op()))
            return Term{{}, 0, *n};
        if (e.is("hp_iota") && !e[0] && e[1])
            return Term{e[1], 1};
        if (!e.is("hp_add") && !e.is("hp_sub") && !e.is("hp_mul"))
            return {};
        const auto l = build(e[0]), r = build(e[1]);
        if (!l || !r || (l->count && r->count && l->count != r->count))
            return {};
        auto n = l->count ? l->count : r->count;
        if (e.is("hp_add"))
            return Term{n, l->a + r->a, l->b + r->b};
        if (e.is("hp_sub"))
            return Term{n, l->a - r->a, l->b - r->b};
        if (l->a && r->a)
            return {};
        return Term{n, l->a * r->b + r->a * l->b, l->b * r->b};
    }
};

void recognize(Program& program, Function& f) {
    Body body(f);
    auto sum = body.result();
    if (!sum.is("hp_fold_add") || sum[0] || !sum.op().args[2].text.empty() || !sum[1].is("hp_select") ||
        !sum[1].op().args[2].text.empty() || !sum[1][1].is("hp_residue"))
        return;
    auto values = sum[1][0], mod = sum[1][1];
    const auto count = mod[0];
    Affine expr;
    auto index = expr.build(mod[1]);
    if (!index || !index->count || !values || !count)
        return;
    const auto extent = index->count;
    if (count != extent) {
        // The same immutable field or length may be read twice before
        // common-subexpression elimination runs.
        const bool same_field = count.is("hp_field") && extent.is("hp_field") && count[0] == extent[0] &&
                                count.op().args[2].text == extent.op().args[2].text;
        const bool same_length = count.is("hp_length") && extent.is("hp_length") && count[1] == extent[1] &&
                                 !count[0] && !extent[0];
        if (!same_field && !same_length)
            return;
    }

    size_t pos = f.code.size() - 1;
    while (pos) {
        const auto id = f.code[pos - 1].result;
        if (!(count != extent && id == count.id) && !expr.terms.contains(id) && id != mod.id &&
            id != sum.id && id != sum[1].id)
            break;
        --pos;
    }
    // Both arguments must already be available and no skipped work
    // can produce an effect. Keep any unrelated prefix in place.
    if (&f.code[pos] > &mod.op() || (values.id > 3 && &f.code[pos] <= &values.op()) ||
        (extent.id > 3 && &f.code[pos] <= &extent.op()))
        return;
    for (const auto& [id, term] : expr.terms)
        if (term.count && &body[id].op() < &f.code[pos])
            return;
    const auto name = f.symbol + "$orbit";
    ModularSum plan{int32_t(index->a), int32_t(index->b)};
    program.notes.push_back(f.title + "  modular orbit sum by gcd, checked prefixes " + name);
    specialize(program, f, pos, {name, plan}, Arg::value(extent.id), Arg::value(values.id), sum.op().args[3]);
}
} // namespace
void modular_sums(ir::Program& program) {
    for (auto& f : program.functions)
        if (!f.visible && f.code.size() <= 256 &&
            std::ranges::any_of(f.code, [](auto& op) { return op.target == "hp_residue"; }))
            recognize(program, f);
}
} // namespace hap::transform
