#include "transform/loops/forms.hpp"

namespace hap::transform::loops {
namespace {
struct Digit {
    int64_t divisor = 1, radix = 0;
};

// A transposed matrix of digits is an interleaved byte stream. The
// order of the expressions specifies the byte order, including repeated
// or omitted positions. Only a single immutable source may be shared.
struct Interleave {
    const Scope& scope;
    Input input;
    std::vector<Digit> digits;

    void collect(Node n) {
        if (n.is("hp_join")) {
            pair(n, "hp_join");
            collect(n[0]);
            collect(n[1]);
            return;
        }
        require(digits.size() < 8);
        Digit d;
        if (n.is("hp_residue")) {
            pair(n, "hp_residue");
            auto radix = n[0].integer();
            require(radix && *radix >= 2 && *radix <= 256);
            d.radix = *radix;
            n = n[1];
        }
        if (n.is("hp_floor")) {
            auto ratio = pair(plain(n, "hp_floor"), "hp_div");
            auto divisor = ratio[1].integer();
            require(divisor && *divisor > 0);
            d.divisor = *divisor;
            n = ratio[0];
        }
        auto x = formal(n, scope);
        if (digits.empty())
            input = x;
        require(input == x);
        digits.push_back(d);
    }
    void extent(Builder& emit, Node shape, Ref count) const {
        if (shape.is("hp_stack")) {
            auto axes = forms::strand(shape);
            require(axes.size() == 2 && axes[0].integer() == int64_t(digits.size()));
            require(formal(plain(axes[1], "hp_length"), scope) == input);
            return;
        }
        require(shape.is("hp_array_literal") && shape.label() == "ℤ");
        auto& bytes = shape.op().args[0].text;
        int64_t axes[3];
        require(bytes.size() == 1 + sizeof axes && bytes.front() == 1);
        std::memcpy(axes, bytes.data() + 1, sizeof axes);
        require(axes[0] == 2 && axes[1] == int64_t(digits.size()) && axes[2] >= 0);
        emit.same(count, emit.constant(axes[2]));
    }
    LoopPlan prove(Node result) {
        auto body = forms::packed(result, Type::u8);
        Node shape;
        if (body.is("hp_ravel")) {
            auto grid = pair(plain(plain(body, "hp_ravel"), "hp_transpose"), "hp_reshape");
            shape = grid[0];
            collect(grid[1]);
        } else {
            for (auto item : forms::strand(body)) {
                require(!item.is("hp_join"));
                collect(item);
            }
        }
        auto width = unsigned(digits.size());
        require(width >= 2);
        Builder emit;
        Buffer out;
        Ref base, value;
        if (shape) {
            auto source = emit.array(input, Type::integer);
            extent(emit, shape, source.size);
            out = emit.space(Type::u8, source.size, width);
            auto i = emit.range(source.size);
            base = emit.mul(i, emit.constant(width));
            value = emit.read(source, i);
        } else {
            out = emit.space(Type::u8, width);
            base = emit.constant(0);
            value = emit.scalar(input);
        }
        for (unsigned j = 0; j < width; ++j) {
            auto [divisor, radix] = digits[j];
            auto digit = emit.binary(Code::quotient, value, emit.constant(divisor));
            if (radix)
                digit = emit.binary(Code::residue, digit, emit.constant(radix));
            emit.write(out, emit.add(base, emit.constant(j)), emit.unary(Code::narrow8, digit));
        }
        if (shape)
            emit.next();
        emit.vector_result(out, out.size);
        auto plan = emit.finish();
        plan.description = "interleaved byte digits, width " + std::to_string(width);
        return plan;
    }
};
} // namespace
LoopPlan packed_words(const Scope& scope, Node result) {
    return Interleave{scope}.prove(result);
}
} // namespace hap::transform::loops
