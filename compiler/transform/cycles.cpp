#include "transform/optimize.hpp"
#include "transform/bytes.hpp"

#include <algorithm>
#include <optional>

namespace hap::transform {
namespace {
using namespace ir;
bool literal(const Instruction& op, std::string_view value) {
    return op.target == "hp_number" && op.args[1].text == value && op.args[2].text == "ℤ";
}

bool zero_guard(const Instruction& op, Id zero) {
    const auto a = op.args[0].id(), b = op.args[1].id();
    const bool equal = op.target == "hp_equal" || op.target == "hp_same";
    return (a == 3 && b == zero && (equal || op.target == "hp_le")) ||
           (a == zero && b == 3 && (equal || op.target == "hp_ge"));
}

// A descending edit of each element in a prefix is a map when the
// selector and destination coincide and the scalar body is independent
// of the index, other cells and the outer environment.
Arg edit(const Function& step, const Function& fn, Program& program) {
    auto& p = step.code;
    if (p.size() != 9)
        return {};
    const bool captured = p[0].target == "hp_field" || p[1].target == "hp_field";
    const auto& self = p[p[0].target == "hp_self" ? 0 : 1];
    const auto& action = captured ? p[p[0].target == "hp_field" ? 0 : 1] : p[4];
    const auto& one = p[1 + captured];
    const auto& index = p[2 + captured];
    const auto& select = p[3 + captured];
    if (self.target != "hp_self" || !literal(one, "1") || index.target != "hp_sub" ||
        index.args[0].id() != 3 || index.args[1].id() != one.result || select.target != "hp_select" ||
        select.args[0].id() != 2 || select.args[1].id() != index.result || !select.args[2].text.empty() ||
        p[5].target != "hp_call" || p[5].args[0].id() != action.result ||
        p[5].args[1].kind != Arg::Kind::null || p[5].args[2].id() != select.result ||
        p[6].target != "hp_update_at" || p[6].args[0].id() != index.result || p[6].args[1].id() != 2 ||
        p[6].args[2].id() != p[5].result || p[7].target != "hp_recur" || p[7].args[0].id() != self.result ||
        p[7].args[1].id() != p[6].result || p[7].args[4].kind != Arg::Kind::immediate ||
        p[8].action != Action::finish || p[8].args[0].id() != p[7].result)
        return {};
    // A named action must be an immutable capture. At run time the
    // selected closure must have exactly one pure native scalar rule.
    if (captured)
        return action.args[0].id() == 1 ? action.args[2] : Arg{};
    if (action.target != "hp_function" || action.args[1].kind != Arg::Kind::null ||
        action.args[2].kind != Arg::Kind::null)
        return {};
    auto body = std::ranges::find(program.functions, action.args[0].text, &Function::symbol);
    if (body == program.functions.end())
        return {};
    auto map = byte_update(*body);
    if (!map)
        return {};
    map->symbol = fn.symbol + "$edit";
    program.byte_maps.push_back(std::move(*map));
    return Arg::addr(program.byte_maps.back().symbol);
}

// Extract the nonzero arm of an exact-integer countdown. The originals
// remain for zero, negative and large starts or a change of overload.
// The body can still call arbitrary code, stop early or perform requests.
std::optional<Function> cycle(Function& fn, Program& program) {
    const auto& code = fn.code;
    const auto n = code.size();
    if (fn.visible || n < 11 || code[n - 2].target != "hp_recur")
        return {};
    const auto& tail = code[n - 2];
    auto minus = std::find_if(code.begin() + 1, code.end() - 2,
                              [&](const Instruction& op) { return op.result == tail.args[2].id(); });
    if (minus == code.end() - 2 || !literal(*(minus - 1), "1") || minus->target != "hp_sub" ||
        minus->args[0].id() != 3 || minus->args[1].id() != (minus - 1)->result ||
        std::ranges::count(code, std::string("hp_recur"), &Instruction::target) != 1)
        return {};
    size_t i = 0;
    while (i < n &&
           (code[i].target == "hp_self" || (code[i].target == "hp_field" && code[i].args[0].id() == 1)))
        ++i;
    if (i + 10 > n || !literal(code[i], "0") || !zero_guard(code[i + 1], code[i].result) ||
        code[i + 2].target != "hp_guard" || code[i + 2].args[0].id() != code[i + 1].result ||
        code[i + 3].action != Action::jump_unless || code[i + 3].args[0].id() != code[i + 2].result)
        return {};
    auto label = std::ranges::find_if(code, [&](const Instruction& op) {
        return op.action == Action::label && op.target == code[i + 3].target;
    });
    if (label == code.end() || label + 1 > minus - 1)
        return {};

    Function step;
    step.title = fn.title + " iteration";
    step.symbol = fn.symbol + "$cycle";
    step.values = fn.values;
    step.code.insert(step.code.end(), code.begin(), code.begin() + static_cast<ptrdiff_t>(i));
    step.code.insert(step.code.end(), label + 1, minus - 1);
    // A shared index such as i ← n - 1 may also feed the selector.
    // Keep that computation when it has uses beyond the tail call.
    if (std::any_of(minus + 1, code.end() - 2, [&](const Instruction& op) {
            return std::ranges::any_of(op.args, [&](const Arg& arg) {
                return arg.kind == Arg::Kind::value && arg.id() == minus->result;
            });
        }))
        step.code.insert(step.code.end(), minus - 1, minus + 1);
    step.code.insert(step.code.end(), minus + 1, code.end());
    step.code[step.code.size() - 2].args[2] = Arg::value(3);

    // Check that no value used in the step depends on the omitted
    // prologue or decrement. A counter read in a closure also counts.
    bool indexed = false;
    std::vector<bool> live(fn.values + 1);
    live[1] = live[2] = live[3] = true;
    for (auto& op : step.code) {
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value) {
                if (!live[arg.id()])
                    return {};
                if (arg.id() == 3 && !(op.target == "hp_recur" && &arg == &op.args[2]))
                    indexed = true;
            }
        live[op.result] = true;
    }
    Arg update;
    if (indexed && label == code.begin() + static_cast<ptrdiff_t>(i) + 5 &&
        code[i + 4].action == Action::finish && code[i + 4].args[0].id() == 2)
        update = edit(step, fn, program);
    const auto id = ++fn.values;
    Instruction fast{Action::call,
                     id,
                     indexed ? "hp_indexed_cycle" : "hp_cycle",
                     {Arg::value(1), Arg::value(2), Arg::value(3), tail.args[3], Arg::addr(step.symbol),
                      Arg::addr(fn.symbol)}};

    Instruction done{Action::exit_if, 0, {}, {Arg::value(id), Arg::value(id)}};
    fn.code.insert(fn.code.begin(), {std::move(fast), std::move(done)});
    if (update.kind != Arg::Kind::null) {
        const auto result = ++fn.values;
        const bool named = update.kind == Arg::Kind::string;
        // Keep the entire counted body as the failure path. Its original
        // scalar invocations determine the source site and fault order.
        program.notes.push_back(fn.title + "  independent indexed updates " + update.text);
        Instruction attempt{
            Action::call,
            result,
            named ? "hp_edit_member" : "hp_edit_cycle",
            {Arg::value(1), Arg::value(2), Arg::value(3), fn.code[0].args[3], update, Arg::addr(fn.symbol)}};
        Instruction complete{Action::exit_if, 0, {}, {Arg::value(result), Arg::value(result)}};
        fn.code.insert(fn.code.begin(), {std::move(attempt), std::move(complete)});
    }
    return step;
}

// These rewrites run after the shape and ownership passes. Only an
// immutable closure environment provides a directly borrowed field.
void branches(Function& fn) {
    std::vector<unsigned> uses(fn.values + 1);
    for (auto& op : fn.code)
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++uses[arg.id()];
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target == "hp_field" && op.args[0].id() == 1)
            op.target = "hp_capture";
        if (!out.empty() && op.target == "hp_guard") {
            auto& compare = out.back();
            if (compare.target == "hp_utf8_test" && uses[compare.result] == 1 &&
                op.args[0].id() == compare.result) {
                op.target = "hp_utf8_guard";
                op.args = compare.args;
                out.pop_back();
            } else if (out.size() >= 3 && (compare.target == "hp_equal" || compare.target == "hp_ne") &&
                       uses[compare.result] == 1 && op.args[0].id() == compare.result) {
                const auto& a = out[out.size() - 3];
                const auto& b = out[out.size() - 2];
                const auto& length = a.target == "hp_length" ? a : b;
                const auto& zero = a.target == "hp_length" ? b : a;
                if (length.target == "hp_length" && literal(zero, "0") && uses[length.result] == 1 &&
                    uses[zero.result] == 1 &&
                    ((compare.args[0].id() == a.result && compare.args[1].id() == b.result) ||
                     (compare.args[1].id() == a.result && compare.args[0].id() == b.result))) {
                    op.target = "hp_empty_guard";
                    op.args = {Arg{}, length.args[1], Arg::imm(compare.target == "hp_ne"), op.args[3]};
                    out.resize(out.size() - 3);
                }
            } else if ((compare.target == "hp_same" || compare.target == "hp_different") &&
                       uses[compare.result] == 1 && op.args[0].id() == compare.result) {
                op.target = compare.target + "_guard";
                op.args[0] = compare.args[0];
                op.args[1] = compare.args[1];
                op.args[2] = compare.args[3];
                out.pop_back();
            }
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}
} // namespace

void cycles(ir::Program& program) {
    const auto before = program.functions.size();
    for (size_t i = 0; i < before; ++i) {
        auto& fn = program.functions[i];
        if (auto step = cycle(fn, program)) {
            program.notes.push_back(fn.title + "  counted tail loop with compiled body");
            program.functions.push_back(std::move(*step));
        }
    }
}

void scalar_branches(ir::Function& fn) {
    branches(fn);
}
} // namespace hap::transform
