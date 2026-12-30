#pragma once
#include "ir/program.hpp"
#include <cstdint>
#include <vector>

namespace hap::machine {
// Only the application backend uses this representation. It cannot
// flow into the public ABI, captures, return values or branch predicates.
struct IntegerFlow {
    enum class Op {
        ordinary,
        literal,
        widen,
        length,
        trailing,
        project,
        apply,
        relay,
        add,
        sub,
        mul,
        minimum,
        maximum
    };
    struct Step {
        Op op = Op::ordinary;
        int64_t literal = 0;
        bool temporary = false;
        unsigned fields = 0;
        bool physical_query = false;
        ir::Id previous_query = 0;
    };
    std::vector<Step> values;
    unsigned calculations = 0, calls = 0, records = 0, paired_queries = 0;
    explicit IntegerFlow(const ir::Function& fn, bool enabled);
};
} // namespace hap::machine
