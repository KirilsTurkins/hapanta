#include "transform/loops/service.hpp"
#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
bool QueueProbe::group(const Term& x) const {
    return x.kind == Kind::array && !x.x && !x.fn && !x.private_vector && x.type == Type::integer &&
           x.data == indices && x.ref == count && x.begin == begin && !x.offset && x.stride == 1 &&
           x.pending.empty();
}
bool QueueProbe::candidates(const Builder& out, const Term& x) const {
    return x.kind == Kind::array && x.x && x.y && group(*x.y) && !x.fn && x.x->kind == Kind::array &&
           x.x->data == input && x.x->ref == rows && !x.x->fn && !x.x->x && !x.x->begin &&
           !x.x->private_vector && x.x->type == Type::integer && x.x->stride == spec.stride &&
           x.x->offset < spec.stride && x.x->pending.empty() && out.immutable(grouped_end);
}

namespace {
LoopPlan rewrite(const LoopPlan& original, const QueueProbe& q, const std::vector<Ref>& ids) {
    auto& code = original.code;
    auto id = [&](Ref raw) {
        require(raw && raw < ids.size() && ids[raw]);
        return ids[raw];
    };
    require(original.format.columns && original.inputs.size() == 1 && original.work.size() == 4 &&
            original.spans.empty() && original.aggregates.empty() && original.recursive);
    auto src = id(q.input.base);
    auto n = id(q.rows), key = id(q.key), fold = id(q.fold), last = id(q.last);
    auto stride = code[code[n].b];
    require(code[src].op == Code::address && !code[src].value && original.inputs[0].rank == 1 &&
            original.inputs[0].type == Type::u8 && code[n].op == Code::quotient &&
            code[n].a == id(q.input.size) && stride.op == Code::literal && stride.value == q.spec.stride);
    require(code[key].op == Code::range && code[code[key].a].op == Code::literal &&
            code[code[key].a].value == q.spec.groups && code[fold].op == Code::range &&
            code[fold].a == id(q.count) && code[last].op == Code::next && fold < last && last - fold <= 1024);
    service::Stream stream{q.spec,
                           src,
                           id(q.indices.base),
                           id(q.positions.base),
                           id(q.begin),
                           id(q.count),
                           id(q.selected),
                           n,
                           fold,
                           last,
                           {},
                           {}};
    auto base = id(q.seeds);
    require(key < base && base < fold && fold - base <= Queues::links);
    for (auto at = base; at < fold; ++at) {
        require(code[at].op == Code::local);
        stream.state.push_back(at);
    }
    service::Service(code, stream).prove();

    // Replace both selections and the fold together. All post-fold
    // uses must resolve to the final scalar fields, the group number,
    // a surviving input or the output table. Any other use declines.
    auto first = id(q.histogram);
    require(first < key && code[first].op == Code::range && code[first].a == n);
    auto result = original;
    auto table = original.format.space;
    for (auto port : {q.counters, q.positions, q.indices})
        require(code[id(port.base)].value != int64_t(table + 1));
    result.work = {original.work[table],
                   {Type::i64, Queues::words * stream.spec.groups},
                   {Type::i64, 0, 1, 0, stream.spec.stride}};
    result.format.space = 0;
    auto& out = result.code;
    out.resize(1);
    std::vector<Ref> map(code.size());
    auto put = [&](LoopStep v) {
        out.push_back(v);
        return unsigned(out.size() - 1);
    };
    auto number = [&](unsigned value) { return put({Code::literal, 0, 0, 0, value}); };
    auto copy = [&](Ref at) {
        auto step = code[at];
        if ((step.op == Code::address || step.op == Code::field) && step.value) {
            if (step.value != int64_t(table + 1))
                return;
            step.value = 1;
        }
        for (auto p : {&step.a, &step.b, &step.c}) {
            if (*p)
                require(map[*p]);
            *p = map[*p];
        }
        map[at] = put(step);
    };
    for (Ref i = 1; i < first; ++i)
        copy(i);
    Aggregate operation{Aggregate::Kind::queues};
    operation.fifo = stream.spec;
    operation.memory = 2;
    result.aggregates.push_back(operation);
    auto data = put({Code::address, 0, 0, 0, 2});
    put({Code::aggregate, map[src], data});
    copy(key);
    auto offset = put({Code::mul, map[key], number(Queues::words)});
    for (auto [name, field] : stream.fields) {
        auto index = field == Queues::stock ? offset : put({Code::add, offset, number(field)});
        map[name] = put({Code::read, data, index});
    }
    for (Ref i = last + 1; i < code.size(); ++i)
        copy(i);
    require(result.valid());
    return result;
}
} // namespace
void fuse_queues(LoopPlan& plan, const QueueProbe& probe, const std::vector<Ref>& ids) {
    try {
        plan = rewrite(plan, probe, ids);
    } catch (const Decline&) {
        // Keep the complete ordered program if any relation is unknown.
    }
}
} // namespace hap::transform::loops
