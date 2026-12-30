#pragma once

#include "common/checkpoint.hpp"

#include <string>
#include <vector>

namespace hap::ir {
struct Arg;
struct Function;
struct Instruction;
struct Checkpoint {
    std::string file;
    std::string name;
    std::string module;
    std::string function;
    debug::Location start, end;
    debug::Location declaration;
    bool entry = false;
};

// The order in this table is the identity sent by a paused executable.
// Ordinals are one based, local to the build and independent of code layout.
struct DebugInfo {
    std::vector<Checkpoint> points;

    void emit(Function& fn, Arg locals, Checkpoint site);
    // The first checkpoint identifies the owning equation, if any.
    bool matches(const Function& fn, const Instruction& op, size_t index, const Checkpoint* first) const;
};
} // namespace hap::ir
