#pragma once
#include "transform/loops/rewrite.hpp"

namespace hap::transform::loops {
void release_private(LoopPlan& plan, unsigned fused);
void conserve(LoopPlan& plan);

namespace pipeline {
struct Window {
    Ref first, last;
};
std::vector<Window> windows(const Steps&);
struct Access {
    unsigned reads = 0, writes = 0;
    bool valid = true;
    unsigned all() const {
        return reads | writes;
    }
    void add(const Steps& code, Ref i) {
        auto v = code[i];
        if (v.op == Code::read)
            reads |= 1u << code[v.a].value;
        else if (v.op == Code::write)
            writes |= 1u << code[v.a].value;
        else if (v.op == Code::span || v.op == Code::aggregate || v.op == Code::successor ||
                 v.op == Code::gcd_sum || v.op == Code::repeat || v.op == Code::leave_if)
            valid = false;
    }
};
bool inline_filter(LoopPlan& plan, Window a, Window b);
void connect(LoopPlan& plan);
} // namespace pipeline
} // namespace hap::transform::loops
