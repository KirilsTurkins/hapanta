#pragma once

#include "common/recurrence.hpp"

#include <compare>
#include <string>
#include <vector>

namespace hap::ir {
// A loop body is a sequence of typed operations and guarded returns.
// Nodes 0 and 1 denote state and input for ordered loops, or left and
// right for independent maps. A skip jumps over exactly one return arm.
enum class StepOp {
    state,
    input,
    literal,
    promote,
    retype,
    mask, // true becomes all one bits in the destination word
    invert,
    negate,
    add,
    sub,
    mul,
    minimum,
    maximum,
    band,
    bor,
    bxor,
    equal,
    ne,
    lt,
    le,
    gt,
    ge,
    assign,
    skip,
    yield
};
struct Step {
    StepOp op;
    Scalar type;
    unsigned a = 0, b = 0;
    uint64_t bits = 0;
    auto operator<=>(const Step&) const = default;
};
constexpr bool step_binary(StepOp op) {
    return op >= StepOp::add && op <= StepOp::ge;
}
constexpr bool step_condition(StepOp op) {
    return op >= StepOp::equal && op <= StepOp::ge;
}
constexpr bool step_value(StepOp op) {
    return op >= StepOp::promote && op <= StepOp::ge;
}
// For records, scalar nodes 0, 2, 3, 4 read the old fields. Each
// return assigns all fields in order before publishing the next state.
struct StateField {
    std::string name;
    Scalar type;
};
// Branch-heavy byte scanners can still reduce to a small finite table.
// The verifier and the exhaustive byte evaluator share this bound.
inline constexpr unsigned max_byte_steps = 512;
struct Recurrence {
    std::string symbol;
    RecurrenceShape shape;
    std::vector<Step> code;
    bool visible = false;
    std::vector<std::string> labels;
    std::vector<StateField> fields;
    bool record() const {
        return !fields.empty();
    }
    bool byte_transition() const {
        return !record() && !shape.mapping() && !shape.countdown && shape.input == Scalar::u8 &&
               shape.state == Scalar::u8;
    }
    std::string layout() const;
    bool valid() const;
    // Live scalars use volatile vector registers followed by the four
    // Win64 home slots. An empty plan means decline specialization.
    std::vector<int> temporaries() const;
};
std::string_view step_name(StepOp op);
} // namespace hap::ir
