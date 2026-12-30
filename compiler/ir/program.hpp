#pragma once

#include "common/shape.hpp"
#include "common/call_pattern.hpp"
#include "common/byte_shape.hpp"
#include "common/byte_query.hpp"
#include "gpu/program.hpp"
#include "ir/recurrence.hpp"
#include "ir/debug.hpp"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace hap::ir {
enum class Element { f32, f64, i32, u8 };
enum class Op {
    left,
    right,
    third,
    literal,
    add,
    sub,
    mul,
    div,
    minimum,
    maximum,
    // These selections return the second operand on ties or unordered
    // inputs. They occur only in a lowered, NaN-preserving expression.
    min_second,
    max_second,
    merge_bits,
    mask_and,
    mask_andnot,
    mask_eq,
    mask_ne,
    mask_lt,
    mask_le,
    bit_and,
    bit_or,
    bit_xor,
    root,
    neg,
    abs,
    sign,
    bit_not,
    floor_float,
    ceil_float,
    shift_left,
    shift_right,
    fma
};
constexpr unsigned arity(Op op) {
    return op <= Op::literal ? 0u : op <= Op::bit_xor ? 2u : op == Op::fma ? 3u : 1u;
}
constexpr bool integer_operation(Op op) {
    return op <= Op::mul || op == Op::neg || op == Op::abs || op == Op::sign || op == Op::minimum ||
           op == Op::maximum || op == Op::bit_not || (op >= Op::bit_and && op <= Op::bit_xor);
}
constexpr bool checks_overflow(Op op) {
    return op == Op::add || op == Op::sub || op == Op::mul || op == Op::neg || op == Op::abs;
}
struct Term {
    Op op;
    unsigned a = 0, b = 0;
    uint64_t bits = 0;
    unsigned c = 0; // third argument of an explicitly fused operation
    bool operator==(const Term&) const = default;
};
enum class Algorithm {
    map,
    sum,
    dot,
    tree,
    minimum,
    maximum,
    matrix,
    bounded_matrix,
    window,
    filter,
    count,
    matches,
    flags,
    swap_bytes,
    axis_sum,
    axis_scan,
    row_sum,
    weighted_rows,
    outer_sum,
    sliding_sum,
    checked_sum,
    checked_scan,
    iterate
};
using Predicate = BytePredicate;
enum class Combine { single, both, either, different };
enum class Third { none, array, scalar };
struct Kernel {
    std::string symbol;
    Element type{};
    Algorithm algorithm{};
    Predicate predicate{};
    Predicate second{};
    Combine combine{};
    bool monad = false;
    bool visible = false;
    bool broadcast = false; // first input points to one scalar, second to the dense frame
    Third third = Third::none;
    unsigned width = 0;
    std::vector<Term> nodes;
    unsigned result = 0;
    unsigned eliminated = 0;
    unsigned simplified = 0;
    std::vector<std::string> sites;
    bool uniform(Op op) const {
        return (broadcast && op == Op::left) || (third == Third::scalar && op == Op::third);
    }
    std::string input_suffix() const {
        if (third == Third::scalar)
            return "two_scalars_";
        return broadcast ? "uniform_" : "";
    }
    bool extreme() const {
        return algorithm == Algorithm::minimum || algorithm == Algorithm::maximum;
    }
    bool row_expression() const {
        if (broadcast || third != Third::none || nodes.empty())
            return false;
        if (monad)
            return nodes[0] == Term{Op::right} &&
                   ((nodes.size() == 1 && result == 0) ||
                    (nodes.size() == 2 && result == 1 && nodes[1] == Term{Op::mul, 0, 0}));
        if (nodes.size() != 3 && nodes.size() != 4)
            return false;
        const auto& term = nodes[2];
        if (term.op < Op::add || term.op > Op::div || term.a > 1 || term.b > 1)
            return false;
        const auto a = nodes[term.a].op, b = nodes[term.b].op;
        if (!((a == Op::left && b == Op::right) || (a == Op::right && b == Op::left)))
            return false;
        return nodes.size() == 3 ? result == 2 : result == 3 && nodes[3] == Term{Op::mul, 2, 2};
    }
    bool encoding = false;     // a scalar observes or constructs the encoding of a floating cell
    bool replay_first = false; // first guard leaves a marker for ordered scalar evaluation
    bool needs_avx2() const {
        for (const auto& t : nodes)
            if (t.op >= Op::floor_float && t.op <= Op::shift_right)
                return true;
        return false;
    }
    bool guarded() const {
        if (encoding)
            return true;
        for (const auto& t : nodes)
            // A fused term replaces two actual strands. Mixing form
            // values with literals in either strand may be invalid.
            if (t.op == Op::fma || (t.op >= Op::mask_and && t.op <= Op::mask_le) || t.op == Op::shift_left ||
                t.op == Op::shift_right)
                return true;
        return false;
    }
    bool needs_fma() const {
        for (const auto& t : nodes)
            if (t.op == Op::fma)
                return true;
        return false;
    }
};

using Id = unsigned;
struct Arg {
    enum class Kind { null, value, immediate, address, string };
    Kind kind{};
    uint64_t bits = 0;
    std::string text;
    static Arg value(Id i) {
        return {Kind::value, i, {}};
    }
    static Arg imm(uint64_t u) {
        return {Kind::immediate, u, {}};
    }
    static Arg addr(std::string name) {
        return {Kind::address, 0, std::move(name)};
    }
    static Arg str(std::string text) {
        return {Kind::string, 0, std::move(text)};
    }
    Id id() const {
        return static_cast<Id>(bits);
    }
};

// Straight-line SSA with conditional early exits. No phi nodes are required
// until general joins are introduced. A zero value ID always denotes null.
enum class Action { call, exit_if, exit_unless, finish, label, jump_if, jump_unless };
struct Instruction {
    Action action{};
    Id result = 0;
    std::string target;
    // Win64 places arguments after the first four in outgoing stack slots.
    std::array<Arg, 6> args{};
};
using PairFields = std::array<std::string, 2>;
inline PairFields pair_fields(std::string a, std::string b) {
    if (b < a)
        a.swap(b);
    return {std::move(a), std::move(b)};
}
struct RecordOp {
    enum class Kind { pair, product, total };
    Kind kind;
    PairFields fields;
    std::string axis;
};
struct Dense {
    Element element;
    Shape shape;
};
struct Outer {
    std::string primitive;
    std::string input;
    Shape axes;
};
struct Function {
    // Only a single, lexically resolved, effect-free equation with no
    // result law can supply a body for interprocedural proofs. A literal
    // true pattern is distinct from a free parameter.
    using Parameters = CallPattern;
    std::string symbol;
    std::string title;
    std::vector<Instruction> code;
    std::map<Id, Dense> dense;
    std::map<Id, Shape> integers;
    std::map<Id, size_t> byte_ranks;
    std::map<Id, std::string> byte_chunks;  // monadic calls with proved boxed outputs
    std::map<Id, std::string> table_calls;  // lexical cell bodies considered for sparse expansion
    std::map<Id, std::string> segment_maps; // verified consumers of a single open box
    std::map<Id, std::string> direct_calls;
    // Typed, pure, non-overloaded scalar bodies in scope at each call.
    std::map<Id, std::shared_ptr<const Recurrence>> word_helpers;
    std::map<Id, std::string> direct_folds;
    Parameters parameters = Parameters::other;
    std::vector<Id> rational_scalars;
    std::map<Id, RecordOp> records;
    std::map<Id, Outer> outer;
    bool specialized = false;
    Id values = 3; // environment, left argument, right argument
    bool visible = false;
    bool request = false; // body of a performed equation
};
// A proven byte cell can be read as big-endian fields and translated
// through an immutable lookup table. Each width produces one byte.
struct ByteMap {
    std::string symbol;
    unsigned input_bytes = 0;
    std::vector<uint8_t> widths;
    std::string table;
    bool visible = false;
    ByteMode mode = ByteMode::fields;
    unsigned digit_bits = 0;
    bool ascii_fields() const {
        if (mode != ByteMode::fields && mode != ByteMode::expansion)
            return false;
        for (auto c : table)
            if (static_cast<unsigned char>(c) >= 128)
                return false;
        return true;
    }
    uint64_t dimensions() const {
        if (mode == ByteMode::expansion) {
            unsigned width = 0;
            for (auto size : widths)
                if (size > width)
                    width = size;
            return ByteShape{mode, 1, width, unsigned(ascii_fields())}.encode();
        }
        return ByteShape{mode, input_bytes, static_cast<unsigned>(widths.size()), digit_bits}.encode();
    }
    bool valid() const {
        if (mode == ByteMode::digits) {
            if (!input_bytes || input_bytes > 64 || !digit_bits || digit_bits > 8 || !table.empty() ||
                widths.empty() || widths.size() > 8 || input_bytes * digit_bits != widths.size() * 8)
                return false;
            for (auto width : widths)
                if (width != 8)
                    return false;
            return true;
        }
        if (digit_bits)
            return false;
        if (mode == ByteMode::expansion) {
            // Each input selects a length and a zero-padded word. These
            // kernels require a private buffer with eight spare bytes.
            if (visible || input_bytes != 1 || widths.size() != 256 || table.size() != 256 * 8)
                return false;
            for (size_t i = 0; i < widths.size(); ++i) {
                if (widths[i] > 8)
                    return false;
                for (auto j = widths[i]; j < 8; ++j)
                    if (table[i * 8 + j])
                        return false;
            }
            return true;
        }
        if (mode == ByteMode::guarded) {
            // The first table contains outputs. The second marks inputs
            // that require the original checked loop and its source sites.
            if (visible || input_bytes != 1 || widths.size() != 1 || widths[0] != 8 || table.size() != 512)
                return false;
            for (size_t j = 256; j < 512; ++j)
                if (table[j] != 0 && table[j] != 1)
                    return false;
            return true;
        }
        if (mode != ByteMode::fields) {
            if (mode != ByteMode::value && mode != ByteMode::predicate)
                return false;
            if (input_bytes != 1 || widths.size() != 1 || widths.front() != 8 || table.size() != 256)
                return false;
            if (mode == ByteMode::predicate)
                for (auto v : table)
                    if (v != 0 && v != 1)
                        return false;
            return true;
        }
        if (!input_bytes || input_bytes > 8 || widths.empty() || widths.size() > 64 || table.empty() ||
            table.size() > 256)
            return false;
        unsigned total = 0;
        for (auto width : widths) {
            if (width < 1 || width > 8 || (size_t{1} << width) > table.size())
                return false;
            total += width;
        }
        return total == input_bytes * 8;
    }
};
struct Specialization;
struct Program {
    std::vector<Function> functions;
    std::vector<Kernel> kernels;
    std::vector<gpu::Kernel> devices;
    std::vector<ByteMap> byte_maps;
    std::vector<Recurrence> recurrences;
    size_t tests = 0;
    size_t literal_arrays = 0;
    std::vector<std::string> notes;
    std::vector<std::shared_ptr<const Specialization>> specializations;
    bool optimized = false;
    DebugInfo debug;
};
// Validate graph dependencies, control flow and the kernel ABI at pass boundaries.
void verify(const Program& program);
void print(std::ostream& out, const Program& program);
} // namespace hap::ir
