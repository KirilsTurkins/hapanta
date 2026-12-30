#pragma once
#include "transform/loops/fields.hpp"

namespace hap::transform::loops::groups {
// A row in the accumulator has one cell per scalar and one span per
// dense inner group. Grouping and formatting do not depend on names.
struct Span {
    unsigned start, width;
    Type type;
};
struct Layout {
    forms::Schema schema;
    std::map<std::string, Span, std::less<>> cells;
    unsigned width = 0, groups = 0;
    Span add(const std::string& field, Type type, unsigned length = 0);
};
struct Contribution {
    Span target;
    Ref condition, amount, bin;
};
void joint(Builder& emit, const fields::Projection& projection, const fields::Row& row, const Layout& layout,
           const std::vector<Contribution>& effects, Ref key, Ref anchor, Buffer target);
struct Table {
    Builder& emit;
    const ProgramGraph& graph;
    Layout layout;
    Buffer data;
    void render(Node sink);
};
LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer);
} // namespace hap::transform::loops::groups
