#include "transform/loops/paths.hpp"

namespace hap::transform::loops::paths {
namespace {
struct Side {
    Buffer seen, info, list;
    Ref first = 0, last = 0, depth = 0;
};
struct Search : Builder {
    const Requests& req;
    Buffer input, edges, incoming, head, output;
    Ref count = 0, ticket = 0, excluded = 0;
    Side left, right;
    explicit Search(const Requests& r) : req(r) {}
    Ref plus(Ref i, int n) {
        return add(i, constant(n));
    }
    Ref times(Ref i, unsigned n) {
        return mul(i, constant(n));
    }
    Ref eq(Ref a, Ref b) {
        return cmp(Code::equal, a, b);
    }
    Ref both(Ref a, Ref b) {
        return binary(Code::bit_and, a, b);
    }
    Ref word(Ref i) {
        auto at = times(i, 2);
        return add(read(input, at), times(read(input, plus(at, 1)), 256));
    }
    void store_word(Ref i, Ref v) {
        write(output, i, binary(Code::residue, v, constant(256)));
        write(output, plus(i, 1), binary(Code::quotient, v, constant(256)));
    }
    void put_node(Ref payload, Ref index, Ref v) {
        if (req.network.batch)
            store_word(add(payload, times(index, 2)), v);
        else
            write(output, index, v);
    }
    Buffer nodes(unsigned extra = 0, unsigned scale = 1, Type type = Type::i32) {
        auto& net = req.network;
        unsigned divisor = net.batch ? 2 * (net.degree + 3 * net.batch) : net.degree;
        return space(type, input.size, scale, extra, divisor);
    }
    // A compact transpose gives each reverse step access to exactly
    // the incoming arcs. Build it once for all exclusions and origins.
    Ref prepare() {
        auto degree = req.network.degree;
        auto arcs = times(count, degree);
        check(count);
        edges = nodes(0, degree);
        incoming = nodes(0, degree);
        head = nodes(1);
        auto k = range(arcs);
        auto v = req.network.batch ? word(plus(k, 1)) : read(input, k);
        check(both(cmp(Code::ge, v, constant(0)), cmp(Code::lt, v, count)));
        write(edges, k, v);
        write(head, v, plus(read(head, v), 1));
        next();
        auto sum = local(constant(0));
        auto node = range(count);
        assign(sum, add(sum, read(head, node)));
        write(head, node, sum);
        next();
        write(head, count, arcs);
        k = range(arcs);
        auto dest = read(edges, k);
        auto pos = plus(read(head, dest), -1);
        write(head, dest, pos);
        write(incoming, pos, binary(Code::quotient, k, constant(degree)));
        next();
        left = {nodes(), nodes(), nodes()};
        right = {nodes(), nodes(), nodes()};
        return arcs;
    }
    // A generation number makes starting a fresh search independent
    // of the size of the graph. The private arrays start at zero.
    void start(Side& side, Ref node, Ref initial) {
        side.first = local(constant(0));
        side.last = local(constant(1));
        side.depth = local(constant(0));
        write(side.list, constant(0), node);
        write(side.info, node, initial);
        write(side.seen, node, ticket);
    }
    void expand(Side& side, bool backwards) {
        auto stop = snapshot(side.last);
        auto depth = plus(side.depth, 1);
        auto i = range(sub(stop, side.first));
        auto u = read(side.list, add(side.first, i));
        auto at = backwards ? read(head, u) : times(u, req.network.degree);
        auto width = backwards ? sub(read(head, plus(u, 1)), at) : constant(req.network.degree);
        auto j = range(width);
        auto v = read(backwards ? incoming : edges, add(at, j));
        when(both(cmp(Code::ne, read(side.seen, v), ticket), cmp(Code::ne, v, excluded)));
        write(side.seen, v, ticket);
        write(side.info, v, backwards ? depth : u);
        write(side.list, side.last, v);
        assign(side.last, plus(side.last, 1));
        end();
        next();
        next();
        assign(side.first, stop);
        assign(side.depth, depth);
        leave(eq(side.first, side.last));
    }
    // Scan the forward frontier even when the reverse expansion
    // created the intersection. Its discovery order breaks ties.
    void meet(Ref pivot) {
        auto i = range(sub(left.last, left.first));
        auto v = read(left.list, add(left.first, i));
        auto hit = both(eq(pivot, constant(-1)), eq(read(right.seen, v), ticket));
        assign(pivot, choose(hit, v, pivot));
        next();
        leave(cmp(Code::ge, pivot, constant(0)));
    }
    void trace(Ref pivot, Ref payload) {
        auto u = local(pivot);
        auto i = range(plus(left.depth, 1));
        put_node(payload, sub(left.depth, i), u);
        assign(u, read(left.info, u));
        next();
        // Reverse parents would break ties in the wrong order. Follow
        // the first original edge that decreases reverse distance.
        assign(u, pivot);
        i = range(right.depth);
        auto at = times(u, req.network.degree);
        auto distance = plus(sub(right.depth, i), -1);
        auto found = local(constant(-1));
        auto j = range(constant(req.network.degree));
        auto v = read(edges, add(at, j));
        auto can = both(eq(read(right.seen, v), ticket), eq(read(right.info, v), distance));
        assign(found, choose(both(eq(found, constant(-1)), can), v, found));
        next();
        check(cmp(Code::ge, found, constant(0)));
        put_node(payload, plus(add(left.depth, i), 1), found);
        assign(u, found);
        next();
    }
    Ref shortest(Ref from, Ref to, Ref skip, Ref payload) {
        excluded = skip;
        auto length = local(constant(0));
        when(both(cmp(Code::ne, from, skip), cmp(Code::ne, to, skip)));
        check(both(cmp(Code::lt, from, count), cmp(Code::lt, to, count)));
        start(left, from, from);
        start(right, to, constant(0));
        auto pivot = local(choose(eq(from, to), from, constant(-1)));
        repeat();
        leave(cmp(Code::ge, pivot, constant(0)));
        expand(left, false);
        meet(pivot);
        expand(right, true);
        meet(pivot);
        again();
        when(cmp(Code::ge, pivot, constant(0)));
        assign(length, plus(add(left.depth, right.depth), 1));
        trace(pivot, payload);
        end();
        end();
        return length;
    }
    void single(Input matrix) {
        input = Builder::matrix(std::move(matrix), Type::integer);
        count = binary(Code::quotient, input.size, constant(req.network.degree));
        same(times(count, req.network.degree), input.size);
        prepare();
        output = nodes(0, 1, Type::integer);
        ticket = constant(1);
        auto from = scalar({3, req.route.from});
        auto to = scalar({3, req.route.to});
        auto skip = scalar({3, req.route.excluded});
        check(both(cmp(Code::ge, from, constant(0)), cmp(Code::ge, to, constant(0))));
        vector_result(output, shortest(from, to, skip, constant(0)));
    }
    void batch(Input port) {
        input = array(std::move(port), Type::u8);
        count = word(constant(0));
        auto rows = times(count, req.network.batch);
        auto start = plus(times(count, req.network.degree), 1);
        same(binary(Code::quotient, input.size, constant(2)), add(start, times(rows, 3)));
        prepare();
        auto keys = space(Type::integer, req.slots);
        auto first = space(Type::i32, req.slots), last = space(Type::i32, req.slots);
        output = space(Type::u8, input.size, 8);
        auto cursor = local(constant(0));
        auto i = range(rows);
        ticket = plus(i, 1);
        auto base = add(start, times(i, 3));
        Ref query[3];
        auto hash = constant(0), key = constant(0);
        for (unsigned j = 0; j < 3; ++j) {
            query[j] = word(plus(base, req.inputs[j]));
            hash = add(hash, times(query[j], req.multipliers[j]));
            key = add(times(key, 65536), query[j]);
        }
        key = plus(key, 1);
        auto slot = binary(Code::residue, hash, constant(req.slots));
        when(eq(read(keys, slot), key));
        assign(cursor,
               span({ByteSpan::Kind::copy}, output, output, read(first, slot), read(last, slot), cursor));
        otherwise();
        write(keys, slot, key);
        write(first, slot, cursor);
        for (unsigned j = 0; j < 3; ++j)
            store_word(plus(cursor, 2 * j), query[req.outputs[j]]);
        auto payload = plus(cursor, 8);
        auto length = shortest(query[0], query[1], query[2], payload);
        store_word(plus(cursor, 6), length);
        assign(cursor, add(payload, times(length, 2)));
        write(last, slot, cursor);
        end();
        next();
        vector_result(output, cursor);
    }
};
} // namespace
LoopPlan search(const Requests& query, Input input) {
    Search emit(query);
    if (query.network.batch)
        emit.batch(std::move(input));
    else
        emit.single(std::move(input));
    auto plan = emit.finish();
    plan.description =
        query.network.batch ? "batched ordered bidirectional search" : "ordered bidirectional search";
    return plan;
}
} // namespace hap::transform::loops::paths
