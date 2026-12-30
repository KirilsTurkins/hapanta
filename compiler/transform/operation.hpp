#pragma once

#include "ir/program.hpp"
#include <optional>

namespace hap::transform {
// Only operations with identical scalar and array element semantics.
inline std::optional<ir::Op> arithmetic_operation(const std::string& target) {
    using ir::Op;
    if (target == "hp_add")
        return Op::add;
    if (target == "hp_sub")
        return Op::sub;
    if (target == "hp_mul")
        return Op::mul;
    if (target == "hp_div")
        return Op::div;
    if (target == "hp_min")
        return Op::minimum;
    if (target == "hp_max")
        return Op::maximum;
    if (target == "hp_band")
        return Op::bit_and;
    if (target == "hp_bor")
        return Op::bit_or;
    if (target == "hp_bxor")
        return Op::bit_xor;
    if (target == "hp_bnot")
        return Op::bit_not;
    if (target == "hp_sign")
        return Op::sign;
    if (target == "hp_neg")
        return Op::neg;
    if (target == "hp_abs")
        return Op::abs;
    if (target == "hp_root")
        return Op::root;
    return {};
}
inline bool allowed_arithmetic(ir::Element type, ir::Op op) {
    using ir::Op;
    if (type == ir::Element::i32)
        return ir::integer_operation(op);
    return op != Op::sign && op != Op::bit_not && (op < Op::bit_and || op > Op::bit_xor);
}
} // namespace hap::transform
