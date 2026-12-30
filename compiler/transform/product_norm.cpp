#include "transform/optimize.hpp"
#include "transform/flow.hpp"
#include "ir/specialization.hpp"

namespace hap::transform {
namespace {
using namespace flow;
// Consume only the complete straight-line tail. In particular, all calls
// before the product (including checks on its operands) still execute.
// Crossing a jump, an unused expression or an effect here would lose work.
struct Tail {
    const std::vector<Instruction>& code;
    size_t pos;
    Id result;
    bool next(std::string_view verb) const {
        if (!pos || !result)
            return false;
        const auto& op = code[pos - 1];
        return op.action == Action::call && op.target == verb && op.result == result;
    }
    bool monad(std::string_view verb) {
        if (!next(verb))
            return false;
        const auto& op = code[--pos];
        result = value(op, 1);
        // Fold carries an axis string. The empty string means the
        // ordinary leading axis. Ravel carries no axis operand.
        const auto axis = verb == "hp_fold_add" ? Arg::Kind::string : Arg::Kind::null;
        return result && op.args[0].kind == Arg::Kind::null && op.args[2].kind == axis &&
               op.args[2].text.empty();
    }
    bool convert() {
        const auto& field = code[--pos];
        if (field.args[2].text != "packed" || !(result = value(field, 0)) || !next("hp_represent"))
            return false;
        const auto& conversion = code[--pos];
        result = value(conversion, 0);
        if (!next("hp_form") || code[pos - 1].args[0].text != "ℤ")
            return false;
        --pos;
        result = value(conversion, 1);
        return result != 0;
    }
};
void recognize(Program& program, Function& f) {
    auto& code = f.code;
    if (f.visible || code.size() < 5 || code.back().action != Action::finish)
        return;
    Tail tail{code, code.size() - 1, value(code.back(), 0)};
    const bool integer = tail.next("hp_field");
    if (integer && !tail.convert())
        return;
    if (!tail.monad("hp_fold_add"))
        return;
    // Raveling before or after a square gives the same order. Summing
    // both axes separately is equivalent under the exactness certificate.
    const bool flattened = tail.next("hp_ravel") || tail.next("hp_fold_add");
    if (flattened && !tail.monad(tail.next("hp_ravel") ? "hp_ravel" : "hp_fold_add"))
        return;
    if (!tail.next("hp_mul"))
        return;
    const auto& square = code[--tail.pos];
    tail.result = value(square, 0);
    if (!tail.result || value(square, 1) != tail.result || square.args[2].kind != Arg::Kind::null)
        return;
    if (!flattened && !tail.monad("hp_ravel"))
        return;
    if (!tail.next("hp_contract"))
        return;
    const auto& product = code[tail.pos - 1];
    if (!value(product, 0) || !value(product, 1) || product.args[2].kind != Arg::Kind::null ||
        product.args[3].kind != Arg::Kind::string)
        return;
    auto name = f.symbol + "$product_norm";
    program.notes.push_back(f.title + "  squared product norm with exactness guard " + name);
    specialize(program, f, tail.pos - 1, {name, ProductNorm{integer}}, product.args[0], product.args[1],
               product.args[3]);
}
} // namespace
void product_norms(ir::Program& program) {
    for (auto& f : program.functions)
        recognize(program, f);
}
} // namespace hap::transform
