#pragma once
#include "transform/loops/terms.hpp"
#include <set>

namespace hap::transform::loops {
// One possible sequence of guards during a fold step. The builder is
// private to the attempt. Only the complete tree is installed.
struct Trace {
    struct Edit {
        Change patch;
        Ref prior;
    };
    const std::vector<bool>& path;
    unsigned cursor = 0;
    std::map<Ref, bool> facts;
    std::map<Ref, std::vector<Edit>> applied;
    std::set<Ref> final;

    bool decide(const Builder& emit, Ref condition);
    void install(Builder& emit, const Term& x, bool commit);
};
} // namespace hap::transform::loops
