#pragma once
#include "ir/input.hpp"
#include "ir/aggregate.hpp"
#include "ir/byte_span.hpp"
#include "common/loop.hpp"
#include <vector>

namespace hap::ir {
enum class LoopOp : uint8_t {
    empty,
    literal,
    field,
    address,
    read,
    write,
    gcd_sum,
    successor,
    aggregate,
    span,
    add,
    sub,
    mul,
    minimum,
    maximum,
    quotient,
    residue,
    bit_and,
    bit_or,
    bit_xor,
    equal,
    ne,
    lt,
    le,
    gt,
    ge,
    choose,
    narrow32,
    narrow8,
    local,
    assign,
    copy,
    check,
    range,
    next,
    when,
    otherwise,
    end,
    repeat,
    leave_if,
    again,
    publish
};
using LoopId = unsigned;
struct LoopStep {
    LoopOp op;
    LoopId a = 0, b = 0, c = 0;
    int64_t value = 0;
    bool operator==(const LoopStep&) const = default;
};
struct LoopInput {
    Input source;
    loop::Element type = loop::Element::integer;
    unsigned rank = 0;
    bool operator==(const LoopInput&) const = default;
};
struct Space {
    // reserve (constant + scale * floor(input.value / divisor)) private elements
    loop::Element type;
    unsigned constant = 0, scale = 0, port = 0, divisor = 1;
    // Outside this interval optional scratch is empty. Kernels must
    // check the resulting capacity before selecting a schedule.
    unsigned minimum = 0, maximum = UINT32_MAX;
};
struct LoopResult {
    loop::Element type;
    std::string name;
    // Scalar, or a prefix of one private buffer. The published word
    // is the vector's final length in elements in the latter case.
    unsigned space = loop::port_limit;
    std::vector<std::string> parents;
};
struct TableFormat {
    unsigned space = 0, columns = 0;
    bool bytes = false;
    std::string prefix, between, separator, suffix;
};
struct LoopPlan {
    static constexpr auto entry = "hp_try_loop";
    std::vector<LoopInput> inputs;
    std::vector<Aggregate> aggregates;
    std::vector<ByteSpan> spans;
    std::vector<Space> work;
    std::vector<LoopResult> outputs;
    // Values are numbered by their instruction. A local is the only
    // mutable name. Its assignments may cross a structured loop edge.
    std::vector<LoopStep> code{{LoopOp::empty}};
    TableFormat format;
    std::string description;
    bool recursive = false;
    bool valid() const;
    bool dyad() const;
    uint64_t layout() const;
    std::string storage() const;
    std::string metadata() const;
    loop::Element element(unsigned port) const {
        return port < inputs.size() ? inputs.at(port).type : work.at(port - inputs.size()).type;
    }
};
} // namespace hap::ir
