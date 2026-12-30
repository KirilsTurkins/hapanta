#include "transform/loops/forms.hpp"

namespace hap::transform::loops {
namespace {
// A scalar text assembled only to obtain its UTF-8 bytes needs one
// bounded destination. The input guards distinguish numbers from
// overloaded display operations on other forms.
struct Printer {
    const Scope& scope;
    Builder emit;
    struct Part {
        Ref number;
        std::string literal;
    };
    std::vector<Part> parts;
    unsigned budget = 0, capacity = 0, fields = 0;

    Ref scalar(Node n) {
        require(++budget <= 256);
        if (auto literal = n.integer())
            return emit.constant(*literal);
        if (n.is("hp_add") || n.is("hp_sub") || n.is("hp_mul")) {
            auto op = n.is("hp_add") ? Code::add : n.is("hp_sub") ? Code::sub : Code::mul;
            pair(n, n.op().target);
            auto right = scalar(n[1]);
            auto left = scalar(n[0]);
            return emit.binary(op, left, right);
        }
        return emit.scalar(formal(n, scope));
    }
    void collect(Node n) {
        require(++budget <= 256 && parts.size() < 64);
        if (n.is("hp_join")) {
            pair(n, "hp_join");
            collect(n[0]);
            collect(n[1]);
        } else if (n.is("hp_text")) {
            auto text = forms::text(n);
            capacity += unsigned(text.size());
            if (!text.empty())
                parts.push_back({0, std::move(text)});
        } else {
            auto value = scalar(plain(n, "hp_show"));
            parts.push_back({value, {}});
            capacity += 20;
            ++fields;
        }
    }
    LoopPlan prove(Node packed) {
        collect(plain(packed, "hp_pack_bytes"));
        require(fields && capacity <= 65536);
        auto dst = emit.space(Type::u8, capacity);
        auto cursor = emit.constant(0);
        for (auto& part : parts) {
            ByteSpan span{part.number ? ByteSpan::Kind::decimal : ByteSpan::Kind::literal};
            span.text = std::move(part.literal);
            cursor = emit.span(std::move(span), {}, dst, cursor, part.number);
        }
        emit.vector_result(dst, cursor);
        auto plan = emit.finish();
        plan.description = "decimal fields to UTF-8, fields=" + std::to_string(fields);
        return plan;
    }
};
} // namespace
LoopPlan printing(const Scope& scope, Node result) {
    return Printer{scope}.prove(result);
}
} // namespace hap::transform::loops
