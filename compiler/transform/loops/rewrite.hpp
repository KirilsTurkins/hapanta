#pragma once
#include "transform/loops/build.hpp"

namespace hap::transform::loops {
using Steps = std::vector<LoopStep>;

// Renumber a verified loop in dominance order. Each old scalar can be
// forwarded to an existing definition or given a new instruction.
struct Rewrite {
    const Steps& code;
    Steps out{{Code::empty}};
    std::vector<Ref> ids;
    explicit Rewrite(const Steps& steps) : code(steps), ids(code.size()) {}
    LoopStep step(Ref i) const {
        auto v = code[i];
        require((!v.a || ids[v.a]) && (!v.b || ids[v.b]) && (!v.c || ids[v.c]));
        v.a = ids[v.a];
        v.b = ids[v.b];
        v.c = ids[v.c];
        return v;
    }
    void insert(Ref i, LoopStep v) {
        ids[i] = unsigned(out.size());
        out.push_back(v);
    }
    void copy_until(Ref start, Ref stop) {
        for (auto j = start; j < stop; ++j)
            insert(j, step(j));
    }
};

void combine_maps(LoopPlan&);
void simplify(LoopPlan&);
} // namespace hap::transform::loops
