#include "transform/loops/service.hpp"

namespace hap::transform::loops::service {
void Trace::check(const Expressions& e) const {
    auto pending = roots;
    std::set<Ref> seen;
    while (!pending.empty()) {
        auto id = pending.back();
        pending.pop_back();
        if (!id || !seen.insert(id).second)
            continue;
        auto v = e[id];
        pending.push_back(v.a);
        pending.push_back(v.b);
    }
    for (auto id : arithmetic)
        require(seen.contains(id));
}

Service::Service(const std::vector<LoopStep>& steps, Stream& stream)
    : code(steps), in(stream), skip(steps.size()) {
    auto n = unsigned(code.size());
    now = variable(n);
    placed = variable(n + 1);
    quantity = variable(n + 2);
    ordered = variable(n + 3);
    ordinal = variable(n + 4);
    zero = number(0);
    one = number(1);
    // Forward successors for the two arms and the exit of a repeat.
    std::vector<Ref> guards;
    Ref loop = 0;
    for (Ref i = in.fold + 1; i < in.last; ++i) {
        switch (code[i].op) {
        case Code::when:
            guards.push_back(i);
            break;
        case Code::otherwise:
        case Code::end:
            require(!guards.empty());
            skip[guards.back()] = i + 1;
            guards.pop_back();
            if (code[i].op == Code::otherwise)
                guards.push_back(i);
            break;
        case Code::repeat:
            require(!loop);
            loop = i;
            break;
        case Code::again:
            require(loop);
            skip[loop] = i + 1;
            loop = 0;
            break;
        default:
            break;
        }
    }
    require(!loop && guards.empty());
    in.spec.amount = UINT32_MAX;
}

Ref Service::read(Trace& t, Ref base, Ref at, unsigned kind) {
    t.roots.push_back(at);
    if (base == in.events) {
        if (at == add(variable(in.begin), variable(in.fold)))
            return now;
        require(t.cursor && at == add(variable(in.begin), ordinal));
        return placed;
    }
    if (base == in.placed) {
        require(t.loop && (!t.cursor || at == t.cursor));
        t.cursor = at;
        return ordinal;
    }
    require(base == in.input);
    auto field = (*this)[at];
    int64_t offset = 0;
    if (field.op == Code::add) {
        auto lhs = field.a, rhs = field.b;
        if ((*this)[lhs].op == Code::literal)
            std::swap(lhs, rhs);
        require((*this)[rhs].op == Code::literal);
        offset = (*this)[rhs].value;
        at = lhs;
    }
    auto& q = in.spec;
    require(offset >= 0 && offset < q.stride);
    bool current = at == mul(now, number(q.stride));
    require(current || (t.cursor && at == mul(placed, number(q.stride))));
    if (current && offset == q.kind)
        return number(kind);
    require(q.amount == UINT32_MAX || q.amount == offset);
    q.amount = unsigned(offset);
    return current ? quantity : ordered;
}

bool Service::safe(Ref condition, Trace& t) {
    auto c = (*this)[condition];
    t.roots.push_back(condition);
    // The stable selection yields only source indices. Its secondary
    // selection contains only in-group positions. Positive pending
    // quantity ensures that its oldest unconsumed entry exists.
    if (c.op != Code::ge && c.op != Code::lt)
        return false;
    bool lower = c.op == Code::ge;
    if (c.a == now || c.a == placed)
        return c.b == (lower ? zero : variable(in.rows));
    if (c.a == ordinal)
        return c.b == (lower ? zero : variable(in.count));
    if (!t.loop || (t.cursor && t.cursor != c.a))
        return false;
    t.cursor = c.a;
    return c.b == (lower ? zero : variable(in.selected));
}

Trace Service::run(unsigned kind, Phase phase) {
    using enum Code;
    Trace t;
    auto& x = t.values;
    x.resize(code.size());
    for (Ref i = 1; i < in.fold; ++i)
        if (code[i].op == literal)
            x[i] = number(code[i].value);
    for (auto id : {in.begin, in.count, in.rows, in.selected, in.fold})
        x[id] = variable(id);
    for (auto id : in.state)
        x[id] = variable(id);
    bool inside = false;
    for (auto i = in.fold + 1; i < in.last;) {
        auto id = i++;
        auto v = code[id];
        auto a = x[v.a], b = x[v.b];
        switch (v.op) {
        case local:
        case copy:
            require(a);
            x[id] = a;
            break;
        case assign:
            require(b && (v.a > in.fold || std::ranges::find(in.state, v.a) != in.state.end()));
            if (inside && v.a < t.loop)
                t.changed.insert(v.a);
            x[v.a] = b;
            break;
        case read:
            require(b);
            x[id] = this->read(t, v.a, b, kind);
            break;
        case check:
            require(a && safe(a, t));
            break;
        case Code::add:
        case Code::sub:
        case Code::mul:
        case minimum:
        case bit_or:
        case equal:
        case ne:
        case ge:
        case lt:
            x[id] = binary(v.op, a, b);
            if (v.op == Code::add || v.op == Code::sub || v.op == Code::mul)
                t.arithmetic.insert(x[id]);
            break;
        case repeat:
            require(!inside && !t.loop);
            inside = true;
            t.loop = id;
            t.entry = x;
            if (phase != Phase::initial) {
                for (auto j = in.fold + 1; j < id; ++j)
                    if (code[j].op == local)
                        x[j] = variable(j);
                // The initial trace proves all prelude arithmetic.
                t.arithmetic.clear();
            }
            break;
        case when: {
            require(a);
            bool take;
            if (!inside) {
                auto p = (*this)[a];
                require(p.op == equal || p.op == ne);
                require((*this)[p.a].op == literal && (*this)[p.b].op == literal);
                take = (p.a == p.b) == (p.op == equal);
            } else if (!t.stop) {
                t.stop = a;
                take = phase == Phase::initial || phase == Phase::exit;
            } else {
                require(!t.done);
                t.done = a;
                take = phase == Phase::whole;
            }
            t.roots.push_back(a);
            if (!take)
                i = skip[id];
            break;
        }
        case otherwise:
            i = skip[id];
            break;
        case end:
            break;
        case leave_if:
            require(inside && a == one && !t.done && (phase == Phase::exit || phase == Phase::initial));
            inside = false;
            i = skip[t.loop];
            break;
        case again:
            require(inside && t.stop && t.done && (phase == Phase::whole || phase == Phase::part));
            return t;
        default:
            throw Decline{};
        }
    }
    require(t.loop && t.stop && !inside && (phase == Phase::exit || phase == Phase::initial));
    for (auto id : in.state)
        t.roots.push_back(t.values[id]);
    t.check(*this);
    return t;
}
} // namespace hap::transform::loops::service
