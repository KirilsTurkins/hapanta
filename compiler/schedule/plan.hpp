#pragma once

#include "ir/program.hpp"

namespace hap::schedule {
struct Location {
    // IDs 0..3 are volatile vector registers, the rest are spill slots.
    // 4 and 5 in the machine file are reserved for spill reloads.
    int id = -1;
    bool memory = false;
};
struct Plan {
    std::vector<Location> locations;
    std::vector<unsigned> order; // node IDs in machine evaluation order
    unsigned saved_spills = 0;
    unsigned spills = 0;
    unsigned unroll = 1;
    unsigned lanes = 1;
    bool vex = false;
};
enum class Repetition { all, once, parity };
Repetition repetition(const ir::Kernel&);
struct AxisPlan {
    unsigned columns;
    unsigned elements;
};
AxisPlan axis(unsigned lanes, unsigned element_bytes, unsigned l2_bytes, bool sum = false);
bool prefer_aligned_packs(const ir::Kernel&);
unsigned cached_map_limit(unsigned element_bytes, unsigned l1_data_bytes);
unsigned store_threshold(const ir::Kernel&, const Plan&, unsigned element_bytes, unsigned l3_bytes);
unsigned tree_stream_threshold(const ir::Kernel&, unsigned element_bytes, unsigned l3_bytes);
Plan floats(const ir::Kernel&, bool avx, bool scalar);
} // namespace hap::schedule
