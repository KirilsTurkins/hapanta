#include "transform/optimize.hpp"
#include "common/polynomial.hpp"

#include <algorithm>
#include <charconv>
#include <optional>

namespace hap::transform {
namespace {
using namespace ir;
// Four products of two bounded coefficients, accumulated in int64_t,
// stay below 2^61 even on a candidate that we ultimately reject.
constexpr int64_t bound = int64_t{1} << 29;
bool fits(int64_t c) {
    return c >= -bound && c <= bound;
}
struct TermValue {
    Id range;
    Cubic c;
};
std::optional<TermValue> literal(const Instruction& op) {
    if (op.args[2].text != "ℤ")
        return {};
    const auto& text = op.args[1].text;
    int64_t value = 0;
    auto end = text.data() + text.size();
    auto [p, ec] = std::from_chars(text.data(), end, value);
    if (p != end || ec != std::errc{} || !fits(value))
        return {};
    return TermValue{0, {value}};
}
bool compute(Cubic& result, std::string_view op, const Cubic& a, const Cubic& b) {
    if (op == "hp_mul") {
        for (size_t i = 0; i < a.size(); ++i)
            for (size_t j = 0; j < b.size(); ++j) {
                if (!a[i] || !b[j])
                    continue;
                if (i + j >= result.size())
                    return false;
                result[i + j] += a[i] * b[j];
            }
    } else {
        for (size_t i = 0; i < a.size(); ++i)
            result[i] = op == "hp_add" ? a[i] + b[i] : a[i] - b[i];
    }
    return std::all_of(result.begin(), result.end(), fits);
}
void reduce_ranges(Function& fn, Program& program) {
    std::vector<size_t> uses(fn.values + 1);
    for (auto& op : fn.code)
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++uses.at(a.id());
    std::vector<std::optional<TermValue>> terms(fn.values + 1);
    std::vector<bool> removed(fn.values + 1);
    size_t start = 0, pending = 0;
    Id range = 0;
    for (size_t i = 0; i < fn.code.size(); ++i) {
        auto& op = fn.code[i];
        if (op.target == "hp_number" && (terms[op.result] = literal(op)))
            continue;
        if (op.target == "hp_iota") {
            start = i;
            range = op.result;
            pending = uses[range];
            terms[range] = TermValue{range, {0, 1}};
            continue;
        }
        if (!range)
            continue;
        // A request, a guard, a different fold or an unrecognised
        // operation ends this straight-line region immediately.
        const auto active = range;
        range = 0;
        if (op.args[1].kind != Arg::Kind::value)
            continue;
        const auto& right = terms[op.args[1].id()];
        if (!right || (right->range && right->range != active))
            continue;
        const bool single = op.target == "hp_single_round";
        if (single || op.target == "hp_fold_add" || op.target == "hp_tree_add") {
            // Every use of every array must be accounted for. A later
            // reference to even one intermediate prevents elimination.
            if (right->range != active || !(op.args[2].text.empty() || op.args[2].text == "0"))
                continue;
            Cubic polynomial = right->c;
            if (single && op.args[0].kind == Arg::Kind::value) {
                // Both vectors must be polynomials of the very same
                // exact index. This proves matching lengths and removes
                // the contraction without changing any rounding.
                const auto& left = terms.at(op.args[0].id());
                if (pending != 2 || !left || left->range != active)
                    continue;
                polynomial = {};
                if (!compute(polynomial, "hp_mul", left->c, right->c))
                    continue;
            } else if (pending != 1 || op.args[0].kind != Arg::Kind::null)
                continue;
            const auto& producer = fn.code[start];
            const auto data = reinterpret_cast<const char*>(polynomial.data());
            op.target = "hp_range_sum";
            op.args = {Arg::str(std::string(data, sizeof(Cubic))), producer.args[1], Arg{}, producer.args[3]};
            for (size_t j = start; j < i; ++j) {
                auto& node = fn.code[j];
                if (node.target != "hp_number")
                    removed[node.result] = true;
            }
            unsigned degree = 3;
            while (degree && !polynomial[degree])
                --degree;
            program.notes.push_back(fn.title + "  exact range sum of degree " + std::to_string(degree) +
                                    " without array storage");
            continue;
        }
        if (op.target != "hp_add" && op.target != "hp_sub" && op.target != "hp_mul" && op.target != "hp_neg")
            continue;
        const std::optional<TermValue> zero = TermValue{0, {}};
        const auto& left = op.target == "hp_neg" ? zero : terms.at(op.args[0].id());
        if (!left || (left->range && left->range != active) || (!left->range && !right->range))
            continue;
        Cubic c{};
        if (!compute(c, op.target, left->c, right->c))
            continue;
        terms[op.result] = TermValue{active, c};
        pending -= size_t(left->range != 0) + size_t(right->range != 0);
        pending += uses[op.result];
        range = active;
    }
    std::erase_if(fn.code, [&](const Instruction& op) { return removed[op.result]; });
}

// Preserve validation at the original ⍳ site. Replacing the result by
// its checked extent is legal across branches and effects only when all
// uses understand that representation. An escaping range stays concrete.
bool extent_consumer(const Instruction& op, size_t index, const std::vector<bool>& i32_form) {
    if (op.action != Action::call)
        return false;
    if (index == 0)
        return op.target == "hp_select";
    if (index != 1)
        return false;
    const auto& t = op.target;
    if (t == "hp_represent")
        return op.args[0].kind == Arg::Kind::value && i32_form[op.args[0].id()];
    return t == "hp_length" || t == "hp_shape" || t == "hp_take" || t == "hp_drop" ||
           t == "hp_take_reversed" || t == "hp_drop_reversed" || t == "hp_fill";
}
void generators(Function& fn, Program& program) {
    std::vector<bool> extent(fn.values + 1), i32_form(fn.values + 1);
    std::vector<unsigned> uses(fn.values + 1);
    for (const auto& op : fn.code) {
        if (op.target == "hp_form" && op.args[0].text == "i32")
            i32_form[op.result] = true;
        if (op.target == "hp_iota")
            extent[op.result] = true;
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& a = op.args[j];
            if (a.kind != Arg::Kind::value)
                continue;
            if (!extent_consumer(op, j, i32_form))
                extent[a.id()] = false;
            ++uses[a.id()];
        }
    }
    for (auto& op : fn.code) {
        if (extent[op.result] && uses[op.result]) {
            op.target = "hp_virtual_extent";
            program.notes.push_back(
                fn.title + "  checked range extent, " + std::to_string(uses[op.result]) +
                (uses[op.result] == 1 ? " use without index storage" : " uses without index storage"));
            continue;
        }
        for (const auto& a : op.args) {
            if (a.kind != Arg::Kind::value || !extent[a.id()])
                continue;
            if (op.target == "hp_represent")
                program.notes.push_back(fn.title + "  i32 index progression without exact cells");
            op.target.insert(3, "virtual_");
            break;
        }
    }
}
} // namespace
void ranges(ir::Program& program) {
    for (auto& fn : program.functions)
        reduce_ranges(fn, program);
    // Give folds over slices a chance to keep a bounded sample before
    // rewriting the remaining generators into materialized slices.
    series(program);
    for (auto& fn : program.functions)
        generators(fn, program);
}
} // namespace hap::transform
