#include "transform/loops/trace.hpp"

namespace hap::transform::loops {
V Analysis::storage(V x, Ref anchor, Ref rows) {
    if (is(x, Kind::initial) || is(x, Kind::array))
        return version(x, anchor, rows);
    if (is(x, Kind::record)) {
        auto value = term(Kind::record);
        for (auto& [key, field] : x->fields)
            value->fields.emplace(key, storage(field, anchor, rows));
        return value;
    }
    x = as_scalar(x);
    return scalar(anchor ? emit.merge(anchor) : emit.local(x->ref), x->type);
}

void Analysis::transfer(V lhs, V rhs, V second, V other) {
    // Parallel copy. A direct reference to a field from the old state
    // must survive writes to that field, including across both arguments
    // of a tail call. Computed expressions already have their own values.
    std::vector<std::pair<Ref, Ref>> writes;
    auto collect = [&](auto&& self, V x, V y) -> void {
        if (!x && !y)
            return;
        if (is(x, Kind::record)) {
            require(is(y, Kind::record) && x->fields.size() == y->fields.size());
            for (auto& [key, item] : x->fields)
                self(self, item, y->field(key));
            return;
        }
        if (is(x, Kind::array)) {
            reconcile(x, y, writes);
            return;
        }
        require(is(x, Kind::scalar));
        y = as_scalar(y, x->type);
        require(x->type == y->type);
        if (x->ref != y->ref)
            writes.emplace_back(x->ref, y->ref);
    };
    collect(collect, lhs, rhs);
    collect(collect, second, other);
    std::vector<Ref> changed;
    for (auto& [dst, src] : writes) {
        if (std::ranges::find(changed, src) != changed.end())
            src = emit.snapshot(src);
        changed.push_back(dst);
    }
    for (auto [dst, src] : writes)
        emit.assign(dst, src);
}
V Analysis::invoke(V f, V a, V b, V dest) {
    require(is(f, Kind::verb) && depth < 24);
    auto& callee = graph.callee(f->source);
    if (f->source.is("hp_rule_cp") && f->source[2].is("hp_with")) {
        require(a && b);
        match(f->source[2], b);
        auto normalized = expect(f->source[4], a);
        if (normalized != a)
            *a = *normalized;
    } else
        signature(f->source, a, b, [&](Node pattern, V x) {
            // Only a whole, conforming cell may bypass rank lifting.
            auto normalized = expect(pattern, x);
            if (normalized != x)
                *x = *normalized;
        });
    ++depth;
    auto result = body(callee, f->x, a, b, dest, f);
    --depth;
    return result;
}

V Analysis::body(const Scope& scope, V env, V a, V b, V dest, V function, Node until) {
    auto& fn = *scope.fn;
    const auto& code = fn.code;
    require(fn.values >= 3 && fn.values <= 1024 && !code.empty() && code.size() <= 1024);
    std::vector<V> names(fn.values + 1);
    const bool recursive = std::ranges::any_of(code, [](auto& op) { return op.target == "hp_recur"; });
    // A restart may remove fields that were used only to capture
    // constants outside this recurrence. Keep exactly the projections
    // proved live, provided every use is a direct field read.
    auto projected = [&](V x, Id id) {
        if (!is(x, Kind::record))
            return x;
        auto out = term(Kind::record);
        for (auto& step : code)
            for (unsigned k = 0; k < step.args.size(); ++k)
                if (flow::value(step, k) == id) {
                    if (k || step.target != "hp_field")
                        return x;
                    auto& name = step.args[2].text;
                    out->fields.emplace(name, x->field(name));
                }
        return out;
    };
    Ref anchor = 0;
    if (recursive) {
        require(!trace);
        require(function && !function->source.is("hp_function"));
        if (a)
            a = storage(projected(a, 2));
        b = storage(projected(b, 3));
        anchor = emit.repeat();
    }
    names[1] = env;
    names[2] = a;
    names[3] = b;
    unsigned guards = 0;
    std::string_view otherwise;
    bool continued = false, terminal = false;
    for (size_t i = 0; i < code.size(); ++i) {
        require(++steps < 16000);
        const auto& op = code[i];
        Node n = scope[op.result];
        auto x = names[flow::value(op, 0)], y = names[flow::value(op, 1)], z = names[flow::value(op, 2)];
        switch (op.action) {
        case Action::call:
            if (n.is("hp_field") && n[0].id == 1 && !env)
                names[op.result] = lexical(n);
            else if (n.is("hp_recur")) {
                require(recursive && is(x, Kind::self) && !op.args[4].bits && i + 2 == code.size() &&
                        code.back().action == Action::finish && flow::value(code.back(), 0) == op.result);
                signature(function->source, y, z, [&](Node pattern, V v) { expect(pattern, v); });
                transfer(a, projected(y, 2), b, projected(z, 3));
                continued = true;
            } else
                names[op.result] = instruction(n, x, y, z);
            if (until && n == until) {
                require(!guards && !recursive);
                return names[op.result];
            }
            break;
        case Action::jump_unless: {
            require(otherwise.empty() && is(x, Kind::scalar) && x->type == Type::flag &&
                    scope[flow::value(op, 0)].is("hp_guard") && !op.target.empty() && guards < 32);
            if (!recursive && (trace || emit.literal(x->ref))) {
                if (trace ? trace->decide(emit, x->ref) : emit[x->ref].value != 0)
                    terminal = true;
                else {
                    do {
                        require(++i < code.size());
                    } while (code[i].action != Action::label || code[i].target != op.target);
                }
                break;
            }
            auto condition = emit.when(x->ref);
            if (!anchor)
                anchor = condition;
            otherwise = op.target;
            ++guards;
            break;
        }
        case Action::finish: {
            if (!continued) {
                require(bool(x));
                if (anchor && !dest)
                    dest = storage(x, anchor);
                if (dest)
                    transfer(dest, x);
                if (recursive)
                    emit.leave(emit.constant(1));
            }
            if (terminal || i + 1 == code.size()) {
                require(otherwise.empty() && (!recursive || (continued && dest)));
                for (unsigned j = 0; j < guards; ++j)
                    emit.end();
                if (recursive)
                    emit.again();
                return dest ? dest : x;
            }
            require(!otherwise.empty() && code[i + 1].action == Action::label &&
                    code[i + 1].target == otherwise);
            ++i;
            otherwise = {};
            emit.otherwise();
            break;
        }
        default:
            throw Decline{};
        }
    }
    throw Decline{};
}
} // namespace hap::transform::loops
