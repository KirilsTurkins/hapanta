#pragma once
#include "transform/loops/forms.hpp"
#include "transform/loops/guards.hpp"

namespace hap::transform::loops::paths {
struct Relation {
    unsigned degree = 0, batch = 0;
    std::string table, queries, edges;
};
struct Route {
    std::string from, to, excluded;
    forms::Schema fields;
};
struct Requests {
    Relation network;
    Route route;
    unsigned slots = 0;
    std::array<unsigned, 3> multipliers{};
    std::array<unsigned, 3> inputs{}, outputs{};
};
Route traversal(const ProgramGraph& graph, Node rule, const Relation& relation);
LoopPlan search(const Requests& query, Input input);
LoopPlan direct(const ProgramGraph& graph, const Scope& scope);
LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer);
} // namespace hap::transform::loops::paths
