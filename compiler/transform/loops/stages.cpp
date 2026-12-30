#include "transform/loops/composition.hpp"

namespace hap::transform::loops::composition {
Item Chain::bind(Item x, Type type, unsigned rank) {
    require(rank <= 1);
    if (x->kind == Kind::external) {
        if (!rank)
            return item(Kind::scalar, type, emit.scalar(x->source, type));
        auto data = emit.array(x->source, type);
        return vector(data, data.size, {data.size, 1});
    }
    require(x->type == type && x->kind == (rank ? Kind::vector : Kind::scalar));
    return x;
}

namespace {
// A merged stage must use its input's logical extent even when the
// physical owner is a larger scratch buffer. Only the producer writes
// to such an input. An index failure replays the enclosing equation.
struct Stage {
    Builder& emit;
    const LoopPlan& plan;
    std::vector<Item> ports;
    std::vector<Ref> ids;
    void check_index(const Item& input, Ref index) {
        if (input->data.size != input->ref)
            emit.check(emit.cmp(Code::lt, index, input->ref));
    }
    Ref transfer(ByteSpan span, Ref a, Ref b, Ref c) {
        Buffer src, dst;
        if (span.reads()) {
            auto& in = ports.at(span.src);
            src = in->data;
            if (src.size != in->ref) {
                if (span.kind == ByteSpan::Kind::encode_runs) {
                    auto end = emit.add(a, emit.constant(span.width));
                    emit.check(emit.cmp(Code::le, end, in->ref));
                } else if (span.kind != ByteSpan::Kind::decode_runs) {
                    require(span.kind == ByteSpan::Kind::copy || span.kind == ByteSpan::Kind::compare);
                    emit.check(emit.cmp(Code::le, b, in->ref));
                }
            }
        }
        if (span.writes() || span.kind == ByteSpan::Kind::compare) {
            auto& out = ports.at(span.dst);
            if (span.kind == ByteSpan::Kind::compare && out->data.size != out->ref)
                emit.check(emit.cmp(Code::le, emit.add(c, emit.sub(b, a)), out->ref));
            if (span.kind == ByteSpan::Kind::decode_runs && out->data.size != out->ref)
                emit.check(emit.cmp(Code::le, emit.add(b, emit.constant(span.width)), out->ref));
            dst = out->data;
        }
        auto end = span.kind == ByteSpan::Kind::decode_runs ? span.src : span.dst;
        const bool verify = span.writes() && ports.at(end)->data.size != ports.at(end)->ref;
        auto next = emit.span(std::move(span), src, dst, a, b, c);
        if (verify)
            emit.check(emit.cmp(Code::le, next, ports[end]->ref));
        return next;
    }
    Ref lower(LoopStep v) {
        auto a = ids[v.a], b = ids[v.b], c = ids[v.c];
        require((!v.a || a) && (!v.b || b) && (!v.c || c));
        auto input = [&]() -> const Item& { return ports.at(size_t(plan.code[v.a].value)); };
        using enum Code;
        switch (v.op) {
        case literal:
            return emit.constant(v.value);
        case address:
            return ports.at(size_t(v.value))->data.base;
        case field:
            return ports.at(size_t(v.value))->ref;
        case Code::read:
            check_index(input(), b);
            return emit.read(input()->data, b);
        case write:
            check_index(input(), b);
            emit.write(input()->data, b, c);
            break;
        case span:
            return transfer(plan.spans.at(size_t(v.value)), a, b, c);
        case choose:
            return emit.choose(a, b, c);
        case narrow8:
        case narrow32:
            return emit.unary(v.op, a);
        case local:
            return emit.local(a);
        case copy:
            return emit.snapshot(a);
        case assign:
            emit.assign(a, b);
            break;
        case check:
            emit.check(a);
            break;
        case range:
            return emit.range(a);
        case next:
            emit.next();
            break;
        case when:
            emit.when(a);
            break;
        case otherwise:
            emit.otherwise();
            break;
        case end:
            emit.end();
            break;
        case publish:
            return a;
        default:
            require(v.op >= add && v.op <= ge);
            return emit.binary(v.op, a, b);
        }
        return 0;
    }
    Item run(Chain& chain) {
        for (auto allocation : plan.work) {
            require(!allocation.minimum && allocation.maximum == UINT32_MAX);
            auto capacity = Bound::fixed(allocation.constant);
            if (allocation.scale) {
                auto& input = ports.at(allocation.port);
                require(input->kind == Kind::vector);
                capacity = input->capacity.times(allocation);
            }
            auto data = capacity.allocate(emit, allocation.type);
            auto count = data.size;
            if (allocation.scale &&
                ports.at(allocation.port)->capacity.source != ports[allocation.port]->ref) {
                auto source = ports[allocation.port]->ref;
                auto groups = emit.binary(Code::quotient, source, emit.constant(allocation.divisor));
                count = emit.add(emit.mul(groups, emit.constant(allocation.scale)),
                                 emit.constant(allocation.constant));
                emit.check(emit.cmp(Code::le, count, data.size));
            }
            ports.push_back(vector(data, count, capacity));
        }
        ids.resize(plan.code.size());
        for (unsigned j = 1; j < plan.code.size(); ++j)
            ids[j] = lower(plan.code[j]);
        const auto first = unsigned(ids.size() - plan.outputs.size());
        if (plan.format.columns)
            return chain.render(plan.format, ports[plan.inputs.size() + plan.format.space], ids[first]);
        auto result = item(Kind::record);
        for (unsigned k = 0; k < plan.outputs.size(); ++k) {
            auto& spec = plan.outputs[k];
            auto ref = ids[first + k];
            Item value;
            if (spec.space == loop::port_limit)
                value = item(Kind::scalar, spec.type, ref);
            else {
                auto& buffer = ports[plan.inputs.size() + spec.space];
                emit.check(emit.cmp(Code::ge, ref, emit.constant(0)));
                if (buffer->ref != ref)
                    emit.check(emit.cmp(Code::le, ref, buffer->ref));
                value = vector(buffer->data, ref, buffer->capacity);
            }
            if (spec.name.empty())
                return value;
            auto current = result;
            for (auto& name : spec.parents) {
                auto& child = current->fields[name];
                if (!child)
                    child = item(Kind::record);
                current = child;
            }
            current->fields.emplace(spec.name, std::move(value));
        }
        return result;
    }
};
} // namespace
Item Chain::invoke(const LoopPlan& plan, Item x) {
    require(!plan.recursive && plan.aggregates.empty() && !plan.dyad());
    Stage stage{emit, plan};
    for (auto& source : plan.inputs) {
        auto arg = source.source.field.empty() ? x : x->field(source.source.field);
        stage.ports.push_back(bind(arg, source.type, source.rank));
    }
    return stage.run(*this);
}
} // namespace hap::transform::loops::composition
