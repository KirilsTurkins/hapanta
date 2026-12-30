#pragma once

#include "x64/generate.hpp"
#include "x64/tree.hpp"
#include "schedule/plan.hpp"

#include <optional>

namespace hap::x64 {
// Each traversal delegates a single packed producer to compute(). A map
// stores it, a fold consumes it, and an axis scan streams its prefixes.
class FloatMap final : public Tree {
    const ir::Kernel& k;
    schedule::Plan plan;
    schedule::AxisPlan row_threshold{};
    bool hoisted = false;
    bool high_states = false;
    schedule::Repetition repetition = schedule::Repetition::all;
    unsigned iteration_state = 0;
    std::vector<unsigned> pins;
    unsigned pinned(unsigned id) const {
        return pins.empty() ? 0u : pins[id];
    }
    void pin_literals();
    void iteration_batch(unsigned lanes, unsigned blocks, bool tail = false, bool copy_only = false);
    void run_iteration(Report&);
    bool large_tree = false;
    unsigned tree_stream = 0;
    bool cache_outer = false;
    unsigned stationary = 0;
    bool alignment_choice = false;
    unsigned cached_limit = 0;
    bool unsigned_peak = false;
    unsigned third_offset = 0;
    void third_input();
    std::map<uint64_t, std::string> constants;

    Memory splat(uint64_t);
    Memory source(const ir::Term&, unsigned delta);
    unsigned physical(unsigned place) const;
    unsigned read(unsigned id, unsigned scratch);
    void fused(const ir::Term&, unsigned dst, unsigned mask);
    unsigned compute(unsigned delta, unsigned mask = 0, std::optional<unsigned> output = {});
    unsigned store_stream = 0, job_stream = 0;
    void align_output();
    size_t streaming_loop();
    size_t aligned_loop();
    void cached_loop();
    void masked_tail();
    void window_packs();

    bool pairwise() const;
    bool reduce() const;
    void collect(unsigned src, bool first);
    void body(unsigned delta, bool first = false);
    void loop(unsigned lanes, unsigned blocks);
    void run_map(Report&);
    void run_extreme(Report&);

    bool axis() const;
    bool dual_axis() const;
    void column();
    void column_loop(unsigned frame, unsigned lanes, unsigned blocks);
    void row_loop(bool first, unsigned lanes, unsigned blocks);
    void row_pass(bool first);
    void row_stream(unsigned frame);
    void run_axis(unsigned frame, Report&);

  public:
    FloatMap(obj::Image&, const ir::Kernel&, Target);
    void write(Report&);
};
} // namespace hap::x64
