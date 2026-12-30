#pragma once
#include "transform/loops/build.hpp"

namespace hap::transform::loops {
struct Term;
// Witnesses for two stable selections produced by the loop builder.
// Indices refer to the unnumbered regions before prelude hoisting.
struct QueueProbe {
    Queues spec;
    Buffer input, counters, indices, positions;
    Ref rows = 0, key = 0, histogram = 0, begin = 0, count = 0, grouped_end = 0;
    Ref selected = 0, selection_end = 0, seeds = 0, fold = 0, last = 0;
    bool group(const Term&) const;
    bool candidates(const Builder&, const Term&) const;
};
void fuse_queues(LoopPlan& plan, const QueueProbe& probe, const std::vector<Ref>& ids);
} // namespace hap::transform::loops
