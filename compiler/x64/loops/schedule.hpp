#pragma once
#include "x64/loops/decimal.hpp"
#include "x64/loops/gates.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <numeric>

namespace hap::x64::loops {
struct Lifetime {
    uint64_t weight = 0;
    unsigned slot = 0;
    bool omit = false;
};

namespace allocation {
class Set {
    std::vector<uint64_t> words;

  public:
    explicit Set(size_t count) : words((count + 63) / 64) {}
    bool operator==(const Set&) const = default;
    void add(Id i) {
        if (i)
            words[i / 64] |= uint64_t{1} << (i % 64);
    }
    void remove(Id i) {
        words[i / 64] &= ~(uint64_t{1} << (i % 64));
    }
    bool contains(Id i) const {
        return (words[i / 64] >> (i % 64)) & 1;
    }
    void include(const Set& x) {
        for (size_t i = 0; i < words.size(); ++i)
            words[i] |= x.words[i];
    }
    bool intersects(const Set& x) const {
        for (size_t i = 0; i < words.size(); ++i)
            if (words[i] & x.words[i])
                return true;
        return false;
    }
    template <class F> void each(F f) const {
        for (unsigned i = 0; i < words.size(); ++i)
            for (auto x = words[i]; x; x &= x - 1)
                f(i * 64 + std::countr_zero(x));
    }
};
struct Edge {
    std::array<Id, 3> uses{};
    Id def = 0, fallthrough = 0, branch = 0;
    unsigned weight = 0;
    bool move = false, discardable = false;
    bool skip(const Set& out) const {
        return discardable && !out.contains(def);
    }
};
struct Move {
    Id dst, src;
    unsigned weight;
};
} // namespace allocation

// Reconstruct the two successors of each instruction. In particular,
// a conditional return goes straight to the end of its branch, and a
// tail call leaves the loop only through its explicit break.
struct Schedule {
    std::vector<Lifetime> values;
    std::vector<unsigned> checked;
    std::vector<proof::Fact> facts;
    std::vector<proof::Digits> digits;
    std::vector<unsigned> preserved;
    unsigned slots = 0, reclaimed = 0, covered = 0;
    std::vector<Gate> gates;
    struct Scale {
        Id index;
        unsigned bins;
    };
    std::vector<Scale> scales;
    std::vector<unsigned> scale_slot;
    using Edge = allocation::Edge;
    using Set = allocation::Set;
    // Every range entry performs an unsigned check against fuel before
    // using the extent. It also excludes negative signed extents. Only
    // plain copies, literals and port loads can precede that check: no
    // access or calculation may depend on the predicate in between.
    static bool covered_check(const std::vector<ir::LoopStep>& code, Id i) {
        using enum Op;
        const auto predicate = code[code[i].a];
        for (auto k = i + 1; k < code.size(); ++k) {
            const auto v = code[k];
            if (v.op == literal || v.op == local || v.op == copy || v.op == address || v.op == field)
                continue;
            if (v.op != range)
                return false;
            const auto operand = [&](Id id) -> proof::Interval {
                if (id == v.a)
                    return {0, loop::fuel};
                if (code[id].op == literal)
                    return {code[id].value, code[id].value};
                return {};
            };
            return proof::compare(predicate.op, operand(predicate.a), operand(predicate.b)).lo == 1;
        }
        return false;
    }
    std::vector<Edge> edges(const std::vector<ir::LoopStep>& code) {
        using enum Op;
        std::vector<Id> condition, loops;
        std::vector<std::vector<Id>> breaks(code.size());
        std::vector<Edge> graph(code.size());
        for (Id i = 1; i < code.size(); ++i) {
            auto v = code[i];
            auto& e = graph[i];
            e.weight = 1u << std::min(16u, 4 * unsigned(loops.size()));
            e.uses = {v.a, v.b, v.c};
            e.fallthrough = i + 1;
            switch (v.op) {
            case literal:
            case check:
            case publish:
            case write:
                break;
            case local:
            case copy:
                e.def = i;
                e.move = e.discardable = true;
                break;
            case assign:
                e.def = v.a;
                e.uses = {v.b};
                e.move = e.discardable = true;
                break;
            case when:
                condition.push_back(i);
                break;
            case otherwise:
                graph[condition.back()].branch = i + 1;
                condition.back() = i;
                e.fallthrough = 0;
                break;
            case end:
                graph[condition.back()].branch = i + 1;
                condition.pop_back();
                break;
            case range:
                e.def = i;
                loops.push_back(i);
                break;
            case next: {
                auto open = loops.back();
                loops.pop_back();
                graph[open].branch = i + 1;
                e.branch = open + 1;
                e.uses = {open, code[open].a};
                break;
            }
            case repeat:
                loops.push_back(i);
                break;
            case leave_if:
                for (auto it = loops.rbegin(); it != loops.rend(); ++it)
                    if (code[*it].op == repeat) {
                        breaks[*it].push_back(i);
                        break;
                    }
                break;
            case again:
                e.fallthrough = loops.back() + 1;
                for (auto j : breaks[loops.back()])
                    graph[j].branch = i + 1;
                loops.pop_back();
                break;
            default:
                e.def = i;
                e.discardable = v.op == field || v.op == address;
                break;
            }
            auto f = facts[i];
            if (f.fused) {
                auto predicate = code[v.a];
                e.uses = {predicate.a, predicate.b};
            }
            if (v.op == check) {
                if (f.proved)
                    e.discardable = true;
                else if (f.fused && covered_check(code, i)) {
                    e.discardable = true;
                    ++covered;
                }
            }
            if (v.op == read || v.op == write)
                e.uses[1] = f.index;
            if (v.op >= equal && v.op <= ge)
                e.discardable = true;
            if (f.proved && (v.op == add || v.op == sub || v.op == mul || v.op == read))
                e.discardable = true;
            if (f.proved && (v.op == narrow8 || v.op == narrow32))
                e.discardable = e.move = true;
            if (f.bucket_index) {
                e.uses = {f.bucket_index};
                e.discardable = true;
                unsigned n = 0;
                for (auto scale : scales) {
                    if (scale.index == f.bucket_index && scale.bins == f.bins)
                        break;
                    ++n;
                }
                if (n == scales.size())
                    scales.push_back({f.bucket_index, f.bins});
                scale_slot[i] = n;
            }
            if (digits[i].width > 1) {
                e.uses = {digits[i].base, digits[i].index};
                e.discardable = digits[i].covered;
            } else if (digits[i].covered)
                e.discardable = true;
            if (!f.proved && (v.op == read || v.op == write) && code[v.b].op == range) {
                // Validate an induction-variable subscript just once.
                auto port = unsigned(code[v.a].value);
                auto n = code[code[v.b].a];
                if (n.op != field || n.value != port)
                    checked[v.b] |= 1u << port;
            }
            for (auto& id : e.uses)
                if (code[id].op == literal)
                    id = 0;
        }
        return graph;
    }
    // The checked fast path requires four live operands in distinct
    // registers (or one shared column). Choose it before compacting
    // slots so the emitter can never fall back to a discarded body.
    bool fits(const Gate& g, unsigned registers) const {
        const Id inputs[] = {g.tests, g.replacements, g.state, g.counter};
        for (auto id : inputs) {
            if (values[id].omit || !values[id].weight || values[id].slot >= registers)
                return false;
            for (auto other : inputs)
                if (id != other && values[id].slot == values[other].slot)
                    return false;
        }
        return true;
    }

    void select_gates(const ir::LoopPlan& plan, unsigned registers) {
        for (Id i = 1; i < plan.code.size(); ++i) {
            if (plan.code[i].op != Op::range)
                continue;
            const auto g = conditional_updates(plan, i);
            if (!g || !fits(g, registers))
                continue;
            gates.push_back(g);
            // No definition inside a verified range escapes. Assignments
            // target locals defined outside it and keep their original
            // interference with everything around the loop.
            for (auto j = i; j <= g.end; ++j)
                values[j] = {0, 0, true};
            i = g.end;
        }
        if (gates.empty())
            return;
        // A surrounding expression can still share any of these slots.
        // Count every surviving name, even a local whose *initializer*
        // is dead but whose later assignments are live.
        std::vector<unsigned> positions(slots);
        for (const auto& v : values)
            if (v.weight)
                positions.at(v.slot) = 1;
        unsigned next = 0;
        for (auto& position : positions)
            if (position)
                position = next++;
        for (auto& v : values)
            if (v.weight)
                v.slot = positions[v.slot];
        reclaimed = slots - next;
        slots = next;
    }
    explicit Schedule(const ir::LoopPlan& plan, unsigned registers)
        : values(plan.code.size()), checked(plan.code.size()), facts(proof::analyze(plan)),
          digits(proof::decimals(plan, facts)), preserved(plan.code.size()), scale_slot(plan.code.size()) {
        const auto graph = edges(plan.code);
        const auto n = unsigned(graph.size());
        std::vector<Set> in(n + 1, Set(n));
        Set live(n);
        auto successors = [&](const Edge& e) {
            live = in[e.fallthrough];
            if (e.branch)
                live.include(in[e.branch]);
        };
        bool changed;
        do {
            changed = false;
            for (Id i = n; i-- > 1;) {
                auto& e = graph[i];
                successors(e);
                if (!e.skip(live)) {
                    live.remove(e.def);
                    for (auto x : e.uses)
                        live.add(x);
                }
                if (live != in[i]) {
                    in[i] = live;
                    changed = true;
                }
            }
        } while (changed);

        // A written name interferes with every name that is still live.
        // Three-address operations also need their operands until the
        // last emitted instruction, including on an overflow path.
        std::vector<Set> conflicts(n, Set(n)), members(n, Set(n));
        std::vector<allocation::Move> copies;
        for (Id i = 1; i < n; ++i) {
            auto& e = graph[i];
            successors(e);
            if (e.skip(live)) {
                values[i].omit = true;
                continue;
            }
            for (auto x : e.uses)
                if (x)
                    values[x].weight += e.weight;
            auto id = e.def;
            if (!id)
                continue;
            values[id].weight += e.weight;
            members[id].add(id);
            if (e.move && e.uses[0])
                copies.push_back({id, e.uses[0], e.weight});
            if (!e.move)
                for (auto x : e.uses)
                    live.add(x);
            live.remove(id);
            conflicts[id].include(live);
            live.each([&](Id x) { conflicts[x].add(id); });
        }

        // Join copy-related names only if no pair of their live ranges
        // interferes. This removes most transfers between versions of
        // an immutable record, including those on mutually exclusive arms.
        std::vector<Id> group(n);
        std::iota(group.begin(), group.end(), 0u);
        std::stable_sort(copies.begin(), copies.end(), [](auto a, auto b) { return a.weight > b.weight; });
        for (auto move : copies) {
            auto a = group[move.dst], b = group[move.src];
            if (a == b || conflicts[a].intersects(members[b]))
                continue;
            members[b].each([&](Id x) { group[x] = a; });
            members[a].include(members[b]);
            conflicts[a].include(conflicts[b]);
            values[a].weight += values[b].weight;
        }
        std::vector<Id> order;
        for (Id i = 1; i < n; ++i)
            if (group[i] == i && values[i].weight)
                order.push_back(i);
        std::stable_sort(order.begin(), order.end(),
                         [&](Id a, Id b) { return values[a].weight > values[b].weight; });
        std::vector<Set> occupied;
        for (auto id : order) {
            for (unsigned slot = 0;; ++slot) {
                if (slot == occupied.size())
                    occupied.emplace_back(n);
                if (conflicts[id].intersects(occupied[slot]))
                    continue;
                occupied[slot].include(members[id]);
                members[id].each([&](Id x) { values[x].slot = slot; });
                break;
            }
        }
        slots = unsigned(occupied.size());
        select_gates(plan, registers);
        for (Id i = 1; i < n; ++i) {
            auto op = plan.code[i].op;
            if (op != Op::aggregate && op != Op::span && op != Op::gcd_sum && op != Op::successor)
                continue;
            successors(graph[i]);
            live.remove(i);
            live.each([&](Id x) {
                auto slot = values[x].slot;
                if (slot < 32)
                    preserved[i] |= 1u << slot;
            });
        }
    }
};
} // namespace hap::x64::loops
