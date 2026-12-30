#pragma once
#include "transform/loops/forms.hpp"
#include "transform/loops/byte_predicate.hpp"

namespace hap::transform::loops::lines {
struct Digit {
    unsigned coefficient, position, zero;
};
struct Index {
    std::string source, starts, ends;
    uint8_t delimiter = 0;
    forms::Schema schema;
};
struct Filter {
    std::string rows, filtered, repeated;
    forms::Schema schema;
    std::vector<uint8_t> accept;
    unsigned radix = 0;
    std::vector<Digit> key;
};
struct Rewrite {
    std::string offsets, bytes;
    ByteSpan mapping{ByteSpan::Kind::expand};
};
struct Part {
    enum class Kind { literal, copy, expand, count, filtered, repeated };
    Kind kind;
    std::string text;
    unsigned offset = 0, length = 0;
};
struct Join {
    std::vector<Part> body, footer;
    Rewrite rewrite;
};
Index delimiters(const ProgramGraph& graph, Node rule);
Filter selection(const ProgramGraph& graph, const Index& index, Node rule);
Rewrite expansion(const ProgramGraph& graph, Node call);
Join pattern(const ProgramGraph& graph, const Index& index, const Filter& filter, Node rule);
LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer);
} // namespace hap::transform::loops::lines
