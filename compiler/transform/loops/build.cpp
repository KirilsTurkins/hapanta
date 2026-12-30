#include "transform/loops/build.hpp"
#include "transform/loops/queues.hpp"

namespace hap::transform::loops {
unsigned Builder::port(Input x, Type type, unsigned rank) {
    require(x.valid());
    for (unsigned i = 0; i < plan.inputs.size(); ++i) {
        auto& existing = plan.inputs[i];
        if (existing.source == x) {
            require(existing.type == type && existing.rank == rank);
            return i;
        }
    }
    const auto index = unsigned(plan.inputs.size());
    require(index < loop::port_limit);
    plan.inputs.push_back({std::move(x), type, rank});
    return index;
}
Buffer Builder::buffer(unsigned index, Type type) {
    return {put({Code::address, 0, 0, 0, index}, true), put({Code::field, 0, 0, 0, index}, true), type};
}
Buffer Builder::space(Type type, unsigned length) {
    auto index = loop::port_limit + unsigned(plan.work.size());
    plan.work.push_back({type, length});
    return buffer(index, type);
}
Buffer Builder::space(Type type, Ref length, unsigned scale, unsigned extra, unsigned divisor) {
    auto n = (*this)[length];
    require(n.op == Code::field && n.value >= 0 && n.value < loop::port_limit);
    auto index = loop::port_limit + unsigned(plan.work.size());
    plan.work.push_back({type, extra, scale, unsigned(n.value), divisor});
    return buffer(index, type);
}
Ref Builder::put(LoopStep step, bool share) {
    require(plan.code.size() < 8192);
    const auto op = step.op;
    const bool stable = op == Code::field || op == Code::address || op == Code::literal;
    if (share) {
        auto start = stable ? 1 : barrier;
        for (auto i = plan.code.size(); i > start;)
            if (plan.code[--i] == step)
                return unsigned(i);
    }
    const auto id = unsigned(plan.code.size());
    plan.code.push_back(step);
    // A previous read is valid only in the same straight-line region
    // and before the next write to a local or scratch buffer.
    if (!share && op != Code::copy && op != Code::local)
        barrier = id + 1;
    return id;
}
Ref Builder::binary(Code op, Ref a, Ref b) {
    auto left = (*this)[a], right = (*this)[b];
    const bool symmetric = op == Code::add || op == Code::mul || op == Code::equal || op == Code::ne ||
                           op == Code::minimum || op == Code::maximum || op == Code::bit_and ||
                           op == Code::bit_or || op == Code::bit_xor;
    if (symmetric && (left.op == Code::literal || (right.op != Code::literal && a > b))) {
        std::swap(a, b);
        std::swap(left, right);
    }
    if (right.op == Code::literal) {
        if (!right.value && (op == Code::add || op == Code::sub || op == Code::bit_or || op == Code::bit_xor))
            return a;
        if (!right.value && (op == Code::mul || op == Code::bit_and))
            return b;
        if (right.value == 1 && (op == Code::mul || op == Code::quotient))
            return a;
    }
    return put({op, a, b}, true);
}
Ref Builder::span(ByteSpan op, Buffer input, Buffer output, Ref a, Ref b, Ref c) {
    auto link = [&](Buffer x) {
        const auto& ptr = (*this)[x.base];
        require(ptr.op == Code::address && x.type == Type::u8);
        return unsigned(ptr.value);
    };
    if (op.reads())
        op.src = link(input);
    if (op.writes() || op.kind == ByteSpan::Kind::compare)
        op.dst = link(output);
    auto index = plan.spans.size();
    plan.spans.push_back(std::move(op));
    return put({Code::span, a, b, c, int64_t(index)});
}
void Builder::result(Type type, Ref value, std::string name) {
    auto index = plan.outputs.size();
    plan.outputs.push_back({type, std::move(name), loop::port_limit, parents});
    put({Code::publish, snapshot(value), 0, 0, int64_t(index)});
}
void Builder::vector_result(Buffer data, Ref count, std::string name) {
    auto port = (*this)[data.base];
    require(port.op == Code::address && port.value >= loop::port_limit);
    result(data.type, count, std::move(name));
    plan.outputs.back().space = unsigned(port.value) - loop::port_limit;
}
void Builder::table(Buffer data, Ref count, TableFormat format) {
    auto port = (*this)[data.base];
    require(port.op == Code::address && port.value >= loop::port_limit && format.columns);
    format.space = unsigned(port.value) - loop::port_limit;
    plan.format = std::move(format);
    result(Type::integer, count);
}
bool Builder::outermost(Ref anchor) const {
    unsigned depth = 0;
    for (Ref i = 1; i < anchor; ++i) {
        auto op = plan.code[i].op;
        if (op == Code::when || op == Code::range || op == Code::repeat)
            ++depth;
        if (op == Code::end || op == Code::next || op == Code::again)
            --depth;
    }
    return !depth;
}
namespace {
// Iteration of one immutable lookup is a power of a function. Keep
// its arbitrary seed and exponent as ordinary scalar operands. The
// verifier has already ruled out uses of loop-local names after next.
void powers(LoopPlan& plan) {
    auto& code = plan.code;
    std::vector<Ref> ids;
    Ref next = 1;
    for (Ref i = 1; i < code.size(); ++i) {
        auto v = code[i];
        if (v.op == Code::range && i + 3 < code.size() && code[i + 1].op == Code::read &&
            code[i + 2].op == Code::assign && code[i + 3].op == Code::next &&
            plan.inputs.size() + plan.work.size() < loop::port_limit) {
            auto step = code[i + 1], update = code[i + 2];
            auto port = unsigned(code[step.a].value);
            if (update.a == step.b && update.b == i + 1 && port < plan.inputs.size() &&
                plan.inputs[port].type == Type::i32) {
                if (ids.empty()) {
                    ids.resize(code.size());
                    for (Ref j = 0; j < i; ++j)
                        ids[j] = j;
                }
                auto work = plan.work.size();
                plan.work.push_back({Type::u8, 0, 2, port, 1, 8192, 131072});
                code[next++] = {Code::successor, ids[step.a], ids[v.a], ids[step.b], int64_t(work)};
                code[next] = {Code::assign, ids[update.a], next - 1};
                ++next;
                i += 3;
                continue;
            }
        }
        if (!ids.empty()) {
            v.a = ids[v.a];
            v.b = ids[v.b];
            v.c = ids[v.c];
            ids[i] = next;
            code[next] = v;
        }
        ++next;
    }
    code.resize(next);
}
} // namespace
LoopPlan Builder::finish(const QueueProbe* queues) {
    require(plan.inputs.size() + plan.work.size() <= loop::port_limit);
    // Hoist immutable input metadata and constants. This also keeps
    // each source pointer in one register across nested helpers.
    auto source = std::move(plan.code);
    std::vector<Ref> ids(source.size());
    plan.code = {{Code::empty}};
    std::map<Ref, std::vector<Ref>> before;
    for (Ref i = 1; i < source.size(); ++i)
        if (source[i].op == Code::local && source[i].value)
            before[Ref(source[i].value)].push_back(i);
    std::vector<Ref> order;
    std::vector<bool> moved(source.size());
    for (Ref i = 1; i < source.size(); ++i) {
        for (auto& segment : preludes)
            if (segment.anchor == i) {
                for (Ref j = segment.begin; j < segment.end; ++j) {
                    require(!moved[j]);
                    order.push_back(j);
                    moved[j] = true;
                }
            }
        if (!moved[i])
            order.push_back(i);
    }
    // Every output is committed together, after all checks and private
    // materializations, independent of record field order.
    std::stable_partition(order.begin(), order.end(), [&](Ref id) { return source[id].op != Code::publish; });
    for (bool hoist : {true, false})
        for (auto i : order) {
            auto v = source[i];
            bool port_value = v.op == Code::field || v.op == Code::address;
            if (hoist != (port_value || v.op == Code::literal))
                continue;
            if (v.op == Code::local && v.value)
                continue;
            if (auto it = before.find(i); it != before.end())
                for (auto slot : it->second) {
                    ids[slot] = unsigned(plan.code.size());
                    plan.code.push_back({Code::local, ids[source[slot].a]});
                }
            if (port_value && v.value >= loop::port_limit)
                v.value += int64_t(plan.inputs.size()) - loop::port_limit;
            require((!v.a || ids[v.a]) && (!v.b || ids[v.b]) && (!v.c || ids[v.c]));
            v.a = ids[v.a];
            v.b = ids[v.b];
            v.c = ids[v.c];
            ids[i] = unsigned(plan.code.size());
            plan.code.push_back(v);
        }
    auto relocate = [&](unsigned& port) {
        if (port >= loop::port_limit)
            port = port - loop::port_limit + unsigned(plan.inputs.size());
    };
    for (auto& op : plan.spans) {
        if (op.reads())
            relocate(op.src);
        if (op.writes() || op.kind == ByteSpan::Kind::compare)
            relocate(op.dst);
    }
    require(plan.valid());
    if (queues && queues->last && preludes.size() == 1)
        fuse_queues(plan, *queues, ids);
    powers(plan);
    require(plan.valid());
    return std::move(plan);
}
} // namespace hap::transform::loops
