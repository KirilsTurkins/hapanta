#include "transform/loops/service.hpp"

namespace hap::transform::loops::service {
// Prove the entry relation, the exit projection and both possible
// transitions of one arbitrary nonterminal step. The variables at the
// top of a repeat are fresh. A value captured from its outer call
// cannot accidentally stand in for the current queue state.
void Service::prove() {
    using Q = Queues;
    unsigned push = in.spec.push;
    auto first = run(push, Phase::initial);
    std::set<unsigned> kinds;
    for (auto i = in.fold + 1; i < in.last; ++i) {
        auto v = code[i];
        if (v.op == Code::repeat) {
            i = skip[i] - 1;
            continue;
        }
        if (v.op == Code::equal || v.op == Code::ne)
            for (auto n : {v.a, v.b})
                if (code[n].op == Code::literal && code[n].value >= 0 && code[n].value <= 255 &&
                    unsigned(code[n].value) != push)
                    kinds.insert(unsigned(code[n].value));
    }
    require(kinds.size() == 2);
    auto bind = [&](Ref id, Q::Field role) {
        for (auto& [key, previous] : in.fields)
            require((id == key) == (role == previous));
        in.fields.emplace(id, role);
    };
    Ref pending = 0, stock = 0;
    for (auto id : in.state) {
        auto x = variable(id);
        auto y = first.values[id];
        if (y == add(x, quantity)) {
            bind(id, Q::pending);
            pending = id;
        } else if (y == add(x, one))
            bind(id, Q::tail);
        else
            require(y == x);
    }
    require(pending);
    bool cancellation = false;
    for (auto k : kinds) {
        auto initial = run(k, Phase::initial);
        bool supply = false;
        for (auto id : in.state) {
            auto x = variable(id);
            if (initial.values[id] == x)
                continue;
            require(!supply && !stock && initial.values[id] == add(x, quantity));
            bind(id, Q::stock);
            stock = id;
            supply = true;
        }
        if (supply)
            in.spec.supply = k;
        else {
            require(!cancellation);
            in.spec.remove = k;
            cancellation = true;
        }
    }
    require(cancellation && stock);
    for (auto id : in.state) {
        auto x = code[code[id].a];
        require(x.op == Code::literal && x.value >= 0 && x.value <= (1 << 30));
        if (id == stock)
            in.spec.initial = unsigned(x.value);
        else
            require(!x.value);
    }

    auto verify = [&](unsigned event, bool discover) {
        bool remove = event == in.spec.remove;
        auto initial = run(event, Phase::initial);
        auto exit = run(event, Phase::exit);
        require(initial.loop == exit.loop && !initial.cursor && !exit.cursor);
        std::map<Ref, Ref> carried;
        std::set<Ref> slots;
        for (auto id : in.state) {
            auto local = name(exit.values[id]);
            require(local > in.fold && local < exit.loop && code[local].op == Code::local &&
                    slots.insert(local).second && exit.entry[local] == initial.values[id]);
            carried[id] = local;
        }
        auto x = [&](Ref id) { return variable(carried.at(id)); };
        Ref amount = 0;
        auto start = remove ? quantity : initial.values[stock];
        for (auto i = in.fold + 1; i < exit.loop; ++i) {
            if (code[i].op != Code::local || exit.entry[i] != start)
                continue;
            auto stop = binary(Code::bit_or, eq(x(pending), zero), eq(variable(i), zero));
            if (exit.stop == stop) {
                require(!amount);
                amount = i;
            }
        }
        require(amount && slots.insert(amount).second);
        for (auto phase : {Phase::whole, Phase::part}) {
            auto step = run(event, phase);
            require(step.loop == exit.loop && step.stop == exit.stop);
            for (auto id : step.changed)
                require(slots.contains(id));
            Ref head = 0, used = 0, units = 0;
            for (auto id : in.state) {
                if (step.cursor == x(id))
                    head = id;
                auto left = sub(ordered, x(id));
                auto portion = binary(Code::minimum, variable(amount), left);
                if (step.done == eq(left, portion)) {
                    used = id;
                    units = portion;
                }
            }
            require(head && used);
            bind(head, Q::head);
            bind(used, Q::used);
            require(step.values[amount] == sub(variable(amount), units));
            step.roots.push_back(step.values[amount]);
            auto advance = [&](Q::Field role, Ref before) -> Ref {
                switch (role) {
                case Q::head:
                    return phase == Phase::whole ? add(before, one) : before;
                case Q::used:
                    return phase == Phase::whole ? zero : add(before, units);
                case Q::pending:
                    return sub(before, units);
                case Q::tail:
                    return before;
                case Q::stock:
                    return remove ? before : sub(before, units);
                case Q::shipped:
                    return remove ? before : add(before, units);
                case Q::cancelled:
                    return remove ? add(before, units) : before;
                case Q::elapsed:
                    return remove ? before : add(before, mul(units, sub(now, placed)));
                case Q::deliveries:
                    return remove ? before : add(before, one);
                default:
                    throw Decline{};
                }
            };
            for (auto id : in.state) {
                auto before = x(id);
                auto after = step.values[carried.at(id)];
                step.roots.push_back(after);
                if (!in.fields.contains(id)) {
                    require(discover);
                    if (before == after)
                        continue;
                    for (auto role : {Q::shipped, Q::cancelled, Q::elapsed, Q::deliveries})
                        if (advance(role, before) == after)
                            bind(id, role);
                }
                require(in.fields.contains(id) && advance(in.fields.at(id), before) == after);
            }
            step.check(*this);
        }
    };
    // First bind optional observations. Then check their unchanged
    // values as well, including on earlier arms visited before binding.
    for (bool discover : {true, false})
        for (auto event : {push, in.spec.supply, in.spec.remove})
            verify(event, discover);
    require(in.spec.valid());
}
} // namespace hap::transform::loops::service
