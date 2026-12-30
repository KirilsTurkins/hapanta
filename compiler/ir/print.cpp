#include "ir/inspection.hpp"
#include "ir/specialization.hpp"
#include <algorithm>

#include <iomanip>
#include <ostream>

namespace hap::ir {
namespace {
const char* algorithm(Algorithm a) {
    switch (a) {
    case Algorithm::map:
        return "map";
    case Algorithm::iterate:
        return "map.iterate";
    case Algorithm::sum:
        return "sum.left";
    case Algorithm::dot:
        return "dot.left";
    case Algorithm::tree:
        return "sum.tree";
    case Algorithm::minimum:
        return "minimum";
    case Algorithm::maximum:
        return "maximum";
    case Algorithm::matrix:
        return "matrix.ordered";
    case Algorithm::bounded_matrix:
        return "matrix.bounded";
    case Algorithm::window:
        return "window";
    case Algorithm::filter:
        return "filter";
    case Algorithm::count:
        return "filter.count";
    case Algorithm::matches:
        return "filter.bits";
    case Algorithm::flags:
        return "filter.flags";
    case Algorithm::swap_bytes:
        return "binary.swap";
    case Algorithm::row_sum:
        return "rows.sum.left";
    case Algorithm::weighted_rows:
        return "rows.project.left";
    case Algorithm::axis_sum:
        return "axis.sum.left";
    case Algorithm::outer_sum:
        return "outer.sum.left";
    case Algorithm::sliding_sum:
        return "window.sum.left";
    case Algorithm::axis_scan:
        return "axis.scan.left";
    case Algorithm::checked_sum:
        return "checked.sum";
    case Algorithm::checked_scan:
        return "checked.scan";
    }
    return "?";
}
const char* operation(Op op) {
    switch (op) {
    case Op::left:
        return "left";
    case Op::right:
        return "right";
    case Op::third:
        return "third";
    case Op::literal:
        return "literal";
    case Op::add:
        return "+";
    case Op::sub:
        return "-";
    case Op::mul:
        return "×";
    case Op::div:
        return "÷";
    case Op::minimum:
        return "⌊";
    case Op::maximum:
        return "⌈";
    case Op::min_second:
        return "min.second";
    case Op::max_second:
        return "max.second";
    case Op::merge_bits:
        return "union.bits";
    case Op::mask_and:
        return "mask.and";
    case Op::mask_andnot:
        return "mask.andnot";
    case Op::mask_eq:
        return "mask.=";
    case Op::mask_ne:
        return "mask.≠";
    case Op::mask_lt:
        return "mask.<";
    case Op::mask_le:
        return "mask.≤";
    case Op::bit_and:
        return "∧∵";
    case Op::bit_or:
        return "∨∵";
    case Op::bit_xor:
        return "⊻∵";
    case Op::bit_not:
        return "¬∵";
    case Op::sign:
        return "sign";
    case Op::root:
        return "√";
    case Op::abs:
        return "∣";
    case Op::neg:
        return "negate";
    case Op::floor_float:
        return "floor";
    case Op::ceil_float:
        return "ceiling";
    case Op::shift_left:
        return "bits.left";
    case Op::shift_right:
        return "bits.right";
    case Op::fma:
        return "single-round multiply-add";
    }
    return "?";
}

void print(std::ostream& out, const Kernel& k) {
    const auto type = k.type == Element::i32   ? "i32"
                      : k.type == Element::f32 ? "f32"
                      : k.type == Element::u8  ? "u8"
                                               : "f64";
    out << "\nkernel " << k.symbol << "  " << type << ' ' << algorithm(k.algorithm);
    if (k.broadcast)
        out << " broadcast.left";
    if (k.third != Third::none)
        out << (k.third == Third::scalar ? " broadcast.third" : " array.third");
    if (k.algorithm == Algorithm::window)
        out << " width " << k.width;
    if (k.algorithm == Algorithm::filter || k.algorithm == Algorithm::count ||
        k.algorithm == Algorithm::matches || k.algorithm == Algorithm::flags) {
        constexpr const char* tests[]{"=", "≠", "<", "≤", ">", "≥"};
        out << "  right " << tests[static_cast<unsigned>(k.predicate)] << " left";
        if (k.combine != Combine::single) {
            constexpr const char* logic[]{"", "∧", "∨", "⊻"};
            out << " " << logic[static_cast<unsigned>(k.combine)] << " right "
                << tests[static_cast<unsigned>(k.second)] << " bound";
        }
    }
    out << '\n';
    for (size_t i = 0; i < k.nodes.size(); ++i) {
        const auto& t = k.nodes[i];
        out << "  t" << i << " = " << operation(t.op);
        if (t.op == Op::literal)
            out << " 0x" << std::hex << t.bits << std::dec;
        else if (t.op == Op::shift_left || t.op == Op::shift_right)
            out << " by " << t.bits;
        else if (!arity(t.op) && t.bits)
            out << " offset " << t.bits;
        if (arity(t.op))
            out << " t" << t.a;
        if (arity(t.op) >= 2)
            out << " t" << t.b;
        if (arity(t.op) == 3)
            out << " t" << t.c;
        out << '\n';
    }
    if (!k.nodes.empty())
        out << "  yield t" << k.result << '\n';
}
void argument(std::ostream& out, const Arg& a) {
    switch (a.kind) {
    case Arg::Kind::null:
        out << "_";
        break;
    case Arg::Kind::value:
        out << '%' << a.id();
        break;
    case Arg::Kind::immediate:
        out << "0x" << std::hex << a.bits << std::dec;
        break;
    case Arg::Kind::address:
        out << '&' << a.text;
        break;
    // Literal bytes can contain a binary payload, source text or paths.
    // Keep reports compact and safe to display in a terminal.
    case Arg::Kind::string:
        out << "data[" << a.text.size() << ']';
        break;
    }
}
// Only expose short symbolic fields, form names and exact numbers in
// the input listing. Text, byte strings and source paths stay opaque.
bool symbolic(const Instruction& op, size_t index) {
    const auto& a = op.args[index];
    if (a.kind != Arg::Kind::string || a.text.size() > 80 ||
        std::any_of(a.text.begin(), a.text.end(), [](unsigned char c) { return c < 32 || c == 127; }))
        return false;
    if (index == 0)
        return op.target == "hp_form";
    if (index == 1)
        return op.target == "hp_number";
    return index == 2 && (op.target == "hp_field" || op.target == "hp_with" || op.target == "hp_number" ||
                          op.target == "hp_dimension" || op.target == "hp_array_literal");
}
void print(std::ostream& out, const Function& fn, bool names = false) {
    out << "\nfunction " << fn.symbol << "  " << std::quoted(fn.title) << "  %1 env  %2 left  %3 right\n";
    for (const auto& op : fn.code) {
        out << "  ";
        switch (op.action) {
        case Action::call:
            out << '%' << op.result << " = " << op.target;
            break;
        case Action::finish:
            out << "return";
            break;
        case Action::label:
            out << "label " << op.target;
            break;
        case Action::jump_if:
            out << "jump-if " << op.target;
            break;
        case Action::jump_unless:
            out << "jump-unless " << op.target;
            break;
        case Action::exit_if:
            out << "return-if";
            break;
        case Action::exit_unless:
            out << "return-unless";
            break;
        }
        size_t end = op.args.size();
        while (end && op.args[end - 1].kind == Arg::Kind::null)
            --end;
        for (size_t i = 0; i < end; ++i) {
            out << ' ';
            if (names && symbolic(op, i))
                out << std::quoted(op.args[i].text);
            else
                argument(out, op.args[i]);
        }
        out << '\n';
    }
}
} // namespace
void inspect(std::ostream& out, const Program& p) {
    out << "Verified functions before whole-program optimization\n";
    for (auto& f : p.functions)
        print(out, f, true);
    out << "\nEnd of input functions\n";
}
namespace {
void print_loop(std::ostream& out, const std::string& symbol, const LoopPlan& plan) {
    static constexpr std::string_view names[] = {
        "empty",     "literal", "extent", "address",    "read",      "write", "gcd_sum", "successor.power",
        "aggregate", "span",    "add",    "sub",        "mul",       "min",   "max",     "quotient",
        "residue",   "and",     "or",     "xor",        "eq",        "ne",    "lt",      "le",
        "gt",        "ge",      "choose", "narrow.i32", "narrow.u8", "local", "assign",  "copy",
        "check",     "range",   "next",   "when",       "otherwise", "end",   "repeat",  "leave_if",
        "again",     "publish"};
    static_assert(std::size(names) == unsigned(LoopOp::publish) + 1);
    using enum LoopOp;
    out << "\nloop " << symbol << "  inputs " << plan.inputs.size() << "  private arrays " << plan.work.size()
        << "  outputs " << plan.outputs.size() << '\n';
    unsigned depth = 1;
    for (size_t i = 1; i < plan.code.size(); ++i) {
        auto v = plan.code[i];
        if (v.op == next || v.op == otherwise || v.op == end || v.op == again)
            --depth;
        out << std::string(depth * 2, ' ') << 'v' << i << "  " << names[unsigned(v.op)];
        for (auto id : {v.a, v.b, v.c})
            if (id)
                out << " v" << id;
        if (v.op == literal || v.op == field || v.op == address || v.op == publish || v.op == span ||
            v.op == successor)
            out << "  " << v.value;
        if (v.op == aggregate)
            out << "  " << plan.aggregates.at(size_t(v.value)).name();
        out << '\n';
        if (v.op == range || v.op == when || v.op == otherwise || v.op == repeat)
            ++depth;
    }
    static constexpr std::string_view elements[] = {"ℤ", "i32", "i64", "u8", "flag", "f64"};
    static_assert(std::size(elements) == unsigned(loop::Element::f64) + 1);
    auto port = plan.inputs.size();
    for (auto& m : plan.work) {
        out << "  private p" << port++ << "  " << elements[unsigned(m.type)] << "  capacity " << m.constant;
        if (m.scale)
            out << " + " << m.scale << " × floor(p" << m.port << " / " << m.divisor << ')';
        if (m.minimum || m.maximum != UINT32_MAX)
            out << "  active " << m.minimum << "…" << m.maximum;
        out << '\n';
    }
}
} // namespace
void print(std::ostream& out, const Program& p) {
    for (auto& f : p.functions)
        print(out, f);
    for (auto& k : p.specializations)
        if (auto plan = std::get_if<LoopPlan>(&k->kernel))
            print_loop(out, k->symbol, *plan);
    for (auto& k : p.kernels)
        print(out, k);
    for (auto& k : p.recurrences) {
        if (k.shape.mapping()) {
            out << "\nkernel " << k.symbol << "  word map  ";
            if (k.shape.state != Scalar::none)
                out << scalar_name(k.shape.state) << ' ';
            out << scalar_name(k.shape.input) << " → " << scalar_name(k.shape.output) << '\n';
        } else if (k.record()) {
            out << "\nkernel " << k.symbol << (k.shape.scan ? "  record scan" : "  record fold");
            for (const auto& f : k.fields)
                out << "  " << f.name << "∷" << scalar_name(f.type);
            out << "  input " << scalar_name(k.shape.input) << '\n';
        } else
            out << "\nkernel " << k.symbol << "  "
                << (k.shape.countdown ? "countdown"
                    : k.shape.scan    ? "scan"
                                      : "fold")
                << "  state " << scalar_name(k.shape.state) << "  input " << scalar_name(k.shape.input)
                << '\n';
        for (size_t i = 0; i < k.code.size(); ++i) {
            const auto& s = k.code[i];
            out << "  s" << i << " = " << step_name(s.op);
            if (s.op == StepOp::literal)
                out << " 0x" << std::hex << s.bits << std::dec;
            if (s.op > StepOp::literal)
                out << " s" << s.a;
            if (step_binary(s.op) || s.op == StepOp::skip)
                out << " s" << s.b;
            if (s.op == StepOp::assign)
                out << "  " << k.fields.at(s.b).name;
            if (s.type != Scalar::none)
                out << "  " << scalar_name(s.type);
            out << '\n';
        }
    }
    for (auto& k : p.byte_maps) {
        if (k.mode == ByteMode::expansion) {
            out << "\nkernel " << k.symbol << "  u8 expansion  domain 256  bytes per input 0.."
                << ByteShape::read(k.dimensions()).output << '\n';
            continue;
        }
        if (k.mode == ByteMode::value || k.mode == ByteMode::predicate) {
            out << "\nkernel " << k.symbol << "  u8.map  domain 256  result "
                << (k.mode == ByteMode::predicate ? "flag" : "u8") << '\n';
            continue;
        }
        if (k.mode == ByteMode::digits) {
            out << "\nkernel " << k.symbol << "  u8.pack  input " << k.input_bytes << "  bits "
                << k.digit_bits << "  output " << k.widths.size() << '\n';
            continue;
        }
        out << "\nkernel " << k.symbol << "  u8.fields  input " << k.input_bytes << "  widths";
        for (auto width : k.widths)
            out << ' ' << unsigned(width);
        out << "  table[" << k.table.size() << "]\n";
    }
}
} // namespace hap::ir
