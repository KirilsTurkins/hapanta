#pragma once
#include "transform/loops/forms.hpp"

namespace hap::transform::loops::frames {
using namespace forms;
struct Codec {
    unsigned width, limit;
    ByteSpan operation(bool decode = false) const {
        ByteSpan op{decode ? ByteSpan::Kind::decode_runs : ByteSpan::Kind::encode_runs};
        op.width = width;
        op.limit = limit;
        return op;
    }
};
struct Cursor {
    unsigned width = 0;
    std::string position, bytes;
    Schema schema;
};
struct Layout {
    Codec codec{};
    unsigned blocks = 0;
    std::string prefix;
    std::string data, index, start, offsets;
    unsigned size() const {
        return blocks * codec.width;
    }
};
inline Node add(Node n, int64_t k) {
    pair(n, "hp_add");
    auto left = n[0].integer();
    if (left && *left == k)
        return n[1];
    require(n[1].integer() == k);
    return n[0];
}
inline Node scaled(Node n, int64_t k) {
    pair(n, "hp_mul");
    require(n[0].integer() == k);
    return n[1];
}
inline std::string binary(Node n) {
    require(n.is("hp_text") && n.op().args[1].bits == 2);
    return n.op().args[0].text;
}
inline void unary(Node n) {
    require(n.is("hp_call") && !n[1]);
    pure(n[0].resolve(), false);
}
Codec encoder(const ProgramGraph& graph, Node rule);
Cursor decoder(const ProgramGraph& graph, Node rule);
void directory(const ProgramGraph& graph, Node seal, Node open, Layout& shape);
void recovery(const ProgramGraph& graph, Node verify, const Layout& shape);
LoopPlan analyze(const ProgramGraph& graph, const Scope& root);
LoopPlan stream(const ProgramGraph& graph, const Scope& root, Split nodes);
} // namespace hap::transform::loops::frames
