#include "transform/analysis.hpp"
#include "transform/loops/build.hpp"
#include "transform/loops/groups.hpp"
#include "transform/loops/lines.hpp"
#include "transform/loops/frames.hpp"
#include "transform/loops/paths.hpp"
#include "transform/loops/byte_predicate.hpp"

namespace hap::transform::loops {
LoopPlan packed_words(const Scope&, Node);
LoopPlan printing(const Scope&, Node);
namespace {
using Mask = std::bitset<256>;
struct Classification {
    Builder emit;
    const Scope& scope;
    Aggregate result{Aggregate::Kind::weights};
    Buffer bytes;
    unsigned budget = 0;
    void source(Node n) {
        auto x = emit.array(formal(checked(n, "u8", 1), scope), Type::u8);
        require(!bytes.base || bytes == x);
        bytes = x;
    }
    Mask predicate(Node n) {
        return octets::predicate(n, budget, [&](Node input) { source(input); });
    }
    Ref sum(Node n, unsigned factor = 1) {
        require(++budget <= 256 && factor <= 255);
        if (n.is("hp_add")) {
            auto a = sum(n[0], factor);
            return emit.add(a, sum(n[1], factor));
        }
        if (n.is("hp_mul")) {
            auto a = n[0], b = n[1];
            if (b.integer())
                std::swap(a, b);
            auto weight = a.integer();
            require(weight && *weight >= 0 && *weight <= 255);
            return sum(b, factor * unsigned(*weight));
        }
        if (n.is("hp_length") && n[1].is("hp_where")) {
            auto match = predicate(plain(plain(n, "hp_length"), "hp_where"));
            for (unsigned i = 0; i < 256; ++i)
                if (match[i]) {
                    auto w = result.weights[i] + factor;
                    require(w <= 255);
                    result.weights[i] = uint8_t(w);
                }
            return emit.constant(0);
        }
        Ref base;
        if (auto k = n.integer())
            base = emit.constant(*k);
        else if (n.is("hp_length")) {
            source(plain(n, "hp_length"));
            base = bytes.size;
        } else
            base = emit.scalar(formal(n, scope));
        return emit.mul(base, emit.constant(factor));
    }
    LoopPlan classify(Node n) {
        auto fixed = sum(n);
        require(bytes.base);
        emit.result(Type::integer, emit.add(fixed, emit.observe(bytes, result)));
        return emit.finish();
    }
};

LoopPlan positional(const ProgramGraph& graph, const Scope& scope, Node n) {
    auto ranked = plain(n, "hp_fold_add");
    require(ranked.is("hp_rank") && !ranked[0]);
    auto args = ranked[2];
    unsigned count = 0;
    for (auto f = args; f; f = f[0]) {
        require(f.is("hp_with"));
        ++count;
    }
    require(count == 3 && args.find("left").integer() == 1 && args.find("right").integer() == 1);
    auto fn = args.find("verb");
    signature(fn, false, true, [](Node pattern, bool) { require(dimensions(pattern, "u8") == 1); });
    auto& body = graph.callee(fn);
    auto decoded = pair(expression(body), "hp_decode");
    auto base = decoded[0].integer();
    require(base && *base >= 2 && *base <= 36 && decoded[1] == body[3]);
    auto shape = pair(ranked[1], "hp_reshape");
    auto list = shape[0][0];
    require(shape[0].is("hp_stack") && list.is("hp_push") && list[0].is("hp_push") && !list[0][0]);
    auto width = list[1].integer();
    require(width && *width >= 1 && *width <= 30);
    auto source = shape[1];
    unsigned bias = 0;
    if (source.is("hp_sub")) {
        require(source[1].is("hp_number") && source[1].label() == "u8");
        bias = unsigned(source[1].op().args[0].bits);
        source = source[0];
    }
    Builder emit;
    auto bytes = emit.array(formal(checked(source, "u8", 1), scope), Type::u8);
    auto rows = emit.scalar(formal(list[0][1], scope));
    emit.same(emit.mul(rows, emit.constant(*width)), bytes.size);
    emit.check(bytes.size);
    Aggregate read{Aggregate::Kind::digits};
    read.bias = bias;
    read.base = unsigned(*base);
    read.width = unsigned(*width);
    emit.result(Type::integer, emit.observe(bytes, read));
    return emit.finish();
}

Node neighbors(Node difference, std::string_view op) {
    pair(difference, op);
    auto a = pair(difference[0], "hp_drop"), b = pair(difference[1], "hp_drop");
    require(a[0].integer() == 1 && b[0].integer() == -1 && a[1] == b[1]);
    return a[1];
}
LoopPlan packets(const Scope& scope, Node n) {
    int64_t scale = 1;
    if (n.is("hp_mul")) {
        auto literal = n[0].integer();
        require(bool(literal));
        scale = *literal;
        n = n[1];
    }
    auto ratio = pair(plain(plain(n, "hp_fold_add"), "hp_ceil"), "hp_div");
    auto width = ratio[1].integer();
    require(width && *width >= 1 && *width <= INT32_MAX);
    auto starts = pair(neighbors(ratio[0], "hp_sub"), "hp_join");
    require(flow::singleton(starts[0].op(), 0));
    auto rest = pair(starts[1], "hp_join");
    auto indices = pair(rest[0], "hp_add");
    require(indices[0].integer() == 1);
    auto diff = pair(plain(indices[1], "hp_where"), "hp_ne");
    auto a = pair(diff[0], "hp_drop"), b = pair(diff[1], "hp_drop");
    require(a[1] == b[1] &&
            ((a[0].integer() == -1 && b[0].integer() == 1) || (a[0].integer() == 1 && b[0].integer() == -1)));
    Builder emit;
    auto cells = emit.array(formal(checked(a[1], "i32", 1), scope), Type::i32);
    auto count = single(rest[1]);
    if (count.is("hp_length"))
        require(plain(count, "hp_length") == a[1]);
    else
        emit.same(emit.scalar(formal(count, scope)), cells.size);
    emit.check(cells.size);
    Aggregate read{Aggregate::Kind::packets};
    read.width = unsigned(*width);
    emit.result(Type::integer, emit.mul(emit.observe(cells, read), emit.constant(scale)));
    return emit.finish();
}
} // namespace
LoopPlan observations(const ProgramGraph& graph, const Scope& scope) {
    if (std::ranges::any_of(scope.fn->code, [](auto& op) { return op.action == Action::jump_unless; })) {
        if (scope.constructor.is("hp_rule_cc")) {
            try {
                return paths::direct(graph, scope);
            } catch (const Decline&) {
            }
        }
        return frames::analyze(graph, scope);
    }
    auto n = expression(scope);
    if (n.is("hp_pack_bytes"))
        return printing(scope, n);
    if (n.is("hp_field") && n[0].is("hp_fold")) {
        try {
            return paths::analyze(graph, scope, n);
        } catch (const Decline&) {
        }
    }
    if (n.is("hp_call")) {
        if (n[1])
            return lines::analyze(graph, scope, n);
        auto plan = groups::analyze(graph, scope, n);
        plan.description = "grouped column reductions";
        return plan;
    }
    if (n.is("hp_length") || n.is("hp_field") || n.is("hp_select") || n.is("hp_fold_add")) {
        try {
            return reductions(graph, scope, n);
        } catch (const Decline&) {
        }
    }
    // A partition into octets and an integral dot product both
    // project .packed. Give the reduction its own proof attempt first.
    if (n.is("hp_field") && n.label() == "packed")
        return packed_words(scope, n);
    if (n.is("hp_length") || n.is("hp_fold_max") || n.is("hp_fold_add")) {
        try {
            return indexed(graph, scope, n);
        } catch (const Decline&) {
        }
    }
    if (n.is("hp_fold_add") && n[1].is("hp_rank"))
        return positional(graph, scope, n);
    if ((n.is("hp_mul") && n[1].is("hp_fold_add")) || n.is("hp_fold_add"))
        return packets(scope, n);
    if (n.is("hp_add") || n.is("hp_mul") || n.is("hp_length"))
        return Classification{{}, scope}.classify(n);
    throw Decline{};
}
} // namespace hap::transform::loops
