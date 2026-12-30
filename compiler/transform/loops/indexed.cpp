#include "transform/analysis.hpp"
#include "transform/loops/build.hpp"
#include <bit>

namespace hap::transform::loops {
namespace {
using Kind = Aggregate::Kind;
bool zero_prefix(Node n) {
    auto& data = n.op().args[0].text;
    if (!n.is("hp_array_literal") || n.label() != "i32" || data.size() != 13 || data[0] != 1)
        return false;
    return data[1] == 1 && std::all_of(data.begin() + 2, data.end(), [](auto c) { return !c; });
}
int32_t fixed_word(Node n) {
    require(n.is("hp_number") && n.label() == "i32");
    return std::bit_cast<int32_t>(uint32_t(n.op().args[0].bits));
}
struct Indexed {
    const ProgramGraph& graph;
    const Scope& scope;
    Builder emit;
    Buffer words(Node n) {
        if (n.is("hp_check"))
            n = checked(n, "i32", 1);
        return emit.array(formal(n, scope), Type::i32);
    }
    void publish(Ref x) {
        emit.result(Type::i32, x);
    }
    void prefix(Node n) {
        auto condition = plain(plain(n, "hp_length"), "hp_where");
        require(condition.is("hp_lt") || condition.is("hp_gt"));
        auto x = condition[0], k = condition[1];
        if (condition.is("hp_lt"))
            std::swap(x, k);
        auto data = words(plain(x, "hp_scan_add"));
        Aggregate count{Kind::prefix};
        count.width = uint32_t(fixed_word(k));
        emit.result(Type::integer, emit.observe(data, count));
    }
    void rise(Node n) {
        auto diff = pair(n, "hp_sub");
        auto sums = pair(diff[0], "hp_join");
        require(plain(diff[1], "hp_scan_min") == sums && zero_prefix(sums[0]));
        auto data = words(plain(sums[1], "hp_scan_add"));
        publish(emit.observe(data, {Kind::rise}));
    }
    void groups(Node n) {
        auto f = n[2];
        pure(f, false);
        auto& scope1 = graph.callee(f);
        require(plain(expression(scope1), "hp_fold_add") == scope1[3]);
        auto keys = words(n[0]), values = words(n[1]);
        emit.same(keys.size, values.size);
        emit.check(keys.size);
        publish(emit.observe(keys, {Kind::grouped_max}, values, {}, emit.space(Type::i64, 512)));
    }
    // Prove the write is a pure replacement. The selected argument
    // of the function may be discarded, but its bounds and every
    // destination's uniqueness still have to be checked.
    Node replacement(Node update) {
        require(update.is("hp_update_at"));
        auto invoke = update[2];
        require(invoke.is("hp_call") && !invoke[1]);
        auto focus = pair(invoke[2], "hp_select");
        require(focus[0] == update[1] && focus[1] == update[0]);
        pure(invoke[0], false);
        return expression(graph.callee(invoke[0]));
    }
    Node blank(Node update) {
        auto zero = pair(update[1], "hp_mul");
        require(fixed(zero[0], "i32", 0));
        return zero[1];
    }
    std::pair<Buffer, Buffer> permutation(Node update) {
        auto values = words(replacement(update).resolve()), ids = words(update[0]),
             root = words(blank(update));
        emit.same(values.size, ids.size);
        emit.same(values.size, root.size);
        return {values, ids};
    }
    void gather(Node n) {
        auto keys = words(n[1]);
        if (!n[0].is("hp_update_at")) {
            publish(emit.observe(words(n[0]), {Kind::indexed}, keys));
            return;
        }
        auto [values, ids] = permutation(n[0]);
        auto target = emit.space(Type::i32, values.size, 1);
        publish(emit.observe(values, {Kind::reindexed}, ids, keys, target));
    }
    void ranges(Node n) {
        auto upper = pair(n[0], "hp_select"), lower = pair(n[1], "hp_select");
        require(upper[0] == lower[0]);
        auto sums = pair(upper[0], "hp_join");
        require(zero_prefix(sums[0]));
        auto data = words(plain(sums[1], "hp_scan_add"));
        auto lo = pair(lower[1], "hp_insert_up"), hi = pair(upper[1], "hp_insert_up");
        auto end = pair(hi[1], "hp_add");
        require(hi[0] == lo[0] && lo[1] == end[0]);
        auto window = fixed_word(end[1]);
        require(window > 0 && window <= 65536);
        auto keys = words(lo[0]), queries = words(lo[1]);
        emit.same(keys.size, data.size);
        // On a bounded sorted domain a prefix indexed by the key is
        // exactly the prefix at its lower bound. Equal keys share a bin.
        auto table = emit.space(Type::i32, keys.size, 4, unsigned(window) + 1);
        Aggregate q{Kind::key_ranges};
        q.width = unsigned(window);
        publish(emit.observe(keys, q, data, queries, table));
    }
    void order(Node x, Node n, Aggregate q) {
        Buffer a, b;
        const bool merge = x.is("hp_update_at");
        if (!merge) {
            pair(x, "hp_select");
            require(plain(x[1], "hp_up") == x[0]);
            a = words(x[0]);
            emit.same(a.size, emit.scalar(formal(n, scope)));
        } else {
            // The rank of a left key uses strictly smaller right
            // keys. The right key adds the equal left keys as well.
            auto joined = pair(replacement(x), "hp_join");
            auto initial = pair(blank(x), "hp_join");
            require(joined[0].resolve() == initial[0] && joined[1].resolve() == initial[1]);
            auto both = pair(x[0], "hp_join");
            auto l = pair(both[0], "hp_add"), r = pair(both[1], "hp_add");
            require(l[0] == r[0]);
            auto count = plain(l[0], "hp_iota");
            auto left = pair(l[1], "hp_insert_up"), right = pair(r[1], "hp_insert_up");
            require(left[0] == initial[1] && left[1] == initial[0] && right[0] == initial[0]);
            auto through = pair(right[1], "hp_add");
            require(through[0] == initial[1] && fixed(through[1], "i32", 1));
            auto doubled = pair(n, "hp_mul");
            require(doubled[0].integer() == 2 && formal(doubled[1], scope) == formal(count, scope));
            a = words(initial[0]);
            b = words(initial[1]);
            emit.same(a.size, emit.scalar(formal(count, scope)));
            emit.same(a.size, b.size);
        }
        // Bounded keys admit a direct frequency ordering. Construct a
        // new result in every call and leave both source columns intact.
        auto counts = emit.space(Type::i32, 2048);
        // A padded suffix lets the final short run share one full store.
        auto output = emit.space(Type::i32, a.size, merge ? 2 : 1, 7);
        q.kind = Kind::ranked;
        q.base = unsigned(merge);
        publish(emit.observe(a, q, b, output, counts));
    }
    void periodic(Node n) {
        auto x = n[1], w = n[0];
        require(w.is("hp_field") && w.label() == "packed");
        auto conversion = pair(w[0], "hp_represent");
        require(dimensions(conversion[0], "i32") == 0);
        auto shift = pair(conversion[1], "hp_add");
        auto bias = shift[0].integer();
        auto residue = pair(shift[1], "hp_residue");
        auto width = residue[0].integer();
        auto extent = plain(residue[1], "hp_iota");
        require(bias && *bias >= 0 && *bias <= 256 && width && *width >= 1 && *width <= 256);
        Aggregate q{Kind::periodic};
        q.width = unsigned(*width);
        q.bias = unsigned(*bias);
        Buffer cells;
        if (x.is("hp_ravel")) {
            require(plain(extent, "hp_length") == x);
            auto matrix = plain(plain(x, "hp_ravel"), "hp_transpose");
            cells = emit.matrix(formal(checked(matrix, "i32", 2), scope), Type::i32);
            q.kind = Kind::transpose;
        } else if (x.is("hp_update_at") && !x[0].is("hp_join")) {
            auto [values, ids] = permutation(x);
            emit.same(values.size, emit.scalar(formal(extent, scope)));
            q.kind = Kind::permuted;
            auto out = emit.space(Type::u8, values.size, 1);
            publish(emit.observe(values, q, ids, {}, out));
            return;
        } else if (x.is("hp_select") || x.is("hp_update_at"))
            return order(x, extent, q);
        else {
            cells = words(x);
            emit.same(cells.size, emit.scalar(formal(extent, scope)));
        }
        publish(emit.observe(cells, q));
    }
};
} // namespace
LoopPlan indexed(const ProgramGraph& graph, const Scope& scope, Node n) {
    Indexed x{graph, scope, {}};
    if (n.is("hp_length"))
        x.prefix(n);
    else if (n.is("hp_fold_max")) {
        auto a = plain(n, "hp_fold_max");
        if (a.is("hp_group_sum"))
            x.groups(a);
        else
            x.rise(a);
    } else {
        auto a = plain(n, "hp_fold_add");
        if (a.is("hp_select"))
            x.gather(pair(a, "hp_select"));
        else if (a.is("hp_sub"))
            x.ranges(pair(a, "hp_sub"));
        else
            x.periodic(pair(a, "hp_mul"));
    }
    return x.emit.finish();
}
} // namespace hap::transform::loops
