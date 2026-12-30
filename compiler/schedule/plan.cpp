#include "schedule/plan.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace hap::schedule {
// A proved projection can run once for any positive count. A bitwise
// sign reversal depends only on the count's low bit. Recognize limits
// after arithmetic lowering, including the two signed-zero repairs.
Repetition repetition(const ir::Kernel& k) {
    using ir::Op;
    if (k.algorithm != ir::Algorithm::iterate)
        return Repetition::all;
    const auto& result = k.nodes[k.result];
    if (result.op == Op::right || result.op == Op::literal || k.nodes.front().op != Op::right)
        return Repetition::once;
    if (result.op == Op::neg && k.nodes[result.a].op == Op::right)
        return Repetition::parity;
    if (result.op == Op::abs || result.op == Op::neg) {
        const auto& mag = result.op == Op::neg ? k.nodes[result.a] : result;
        if (mag.op == Op::abs && k.nodes[mag.a].op == Op::right)
            return Repetition::once;
    }

    // A chain of constant floors and ceilings projects onto an
    // interval (possibly a single point). Follow only the nonliteral
    // operand. An absolute value elsewhere in the chain can change
    // this property, e.g. abs(min(x, 2)) at x = -5.
    const bool single = k.type == ir::Element::f32;
    const uint64_t sign = uint64_t{1} << (single ? 31 : 63);
    const auto infinity = single ? 0x7f800000ull : 0x7ff0000000000000ull;
    for (auto id = k.result;;) {
        const auto& n = k.nodes[id];
        if (n.op == Op::right)
            return Repetition::once;
        const auto& bound = n.op == Op::merge_bits || n.op == Op::abs ? k.nodes[n.a] : n;
        if (bound.op != Op::min_second && bound.op != Op::max_second)
            break;
        const auto& literal = k.nodes[bound.a];
        if (literal.op != Op::literal || (literal.bits & ~sign) > infinity)
            break;
        if (n.op == Op::abs && (bound.op != Op::max_second || literal.bits))
            break;
        if (n.op == Op::merge_bits && (bound.op != Op::min_second || n.b != bound.a || literal.bits != sign))
            break;
        id = bound.b;
    }
    return Repetition::all;
}
AxisPlan axis(unsigned lanes, unsigned element_bytes, unsigned l2_bytes, bool sum) {
    // At least two full packs per row. Leave space for the second
    // input, output and unrelated cache users. A missing cache hint
    // chooses the upper bound measured on the development host.
    // A column sum can keep its output in registers until the last
    // row. Keep that traversal longer when packed input fits in L2.
    const auto bytes = sum && lanes > 1
                           ? (l2_bytes ? std::clamp(l2_bytes / 2, 128u << 10, 1u << 20) : 512u << 10)
                           : (l2_bytes ? std::clamp(l2_bytes / 8, 64u << 10, 128u << 10) : 128u << 10);
    return {std::max(2 * lanes, 64 / element_bytes), bytes / element_bytes};
}
// A stream uses three spare registers to delay its first three
// stores. Leave register 4 available for a hoisted left scalar.
unsigned store_threshold(const ir::Kernel& k, const Plan& plan, unsigned bytes, unsigned l3) {
    using ir::Algorithm;
    if (!l3 || !plan.vex || plan.spills || k.third != ir::Third::none || k.nodes.size() > 10 || k.needs_fma())
        return 0;
    if (k.algorithm != Algorithm::map && !(k.algorithm == Algorithm::window && k.width >= 2 && k.width <= 4))
        return 0;
    for (auto loc : plan.locations)
        if (loc.id >= (k.broadcast ? 2 : 3))
            return 0;
    bool a = false, b = false;
    for (const auto& t : k.nodes) {
        a |= t.op == ir::Op::left && !k.broadcast;
        b |= t.op == ir::Op::right;
    }
    // Require input and output buffers together to exceed the measured
    // last-level cache by a quarter. Avoid this path for short buffers.
    const auto cells = 5ull * l3 / (4 * (1u + unsigned(a) + unsigned(b)) * bytes);
    return static_cast<unsigned>(std::clamp<uint64_t>(cells, (4u << 20) / bytes, INT32_MAX));
}
// Large register groups favor cache-resident producers. Once the
// input streams span two last-level caches the shorter schedule
// exposed more independent memory operations on the tuning host.
// A missing cache hint leaves the register schedule unchanged.
unsigned tree_stream_threshold(const ir::Kernel& k, unsigned bytes, unsigned l3) {
    if (!l3)
        return 0;
    bool a = false, b = false, c = false;
    for (const auto& t : k.nodes) {
        a |= t.op == ir::Op::left && !k.broadcast;
        b |= t.op == ir::Op::right;
        c |= t.op == ir::Op::third && k.third == ir::Third::array;
    }
    const auto streams = unsigned(a) + unsigned(b) + unsigned(c);
    if (!streams)
        return 0;
    const auto cells = 2ull * l3 / (streams * bytes);
    return static_cast<unsigned>(std::clamp<uint64_t>(cells, 4096u, INT32_MAX));
}
// A 16-pack group delays the stores of two-input maps that fit in
// L1. Only emit this schedule above the 2 KiB alignment threshold.
// Keep the original loop when no data cache size is available.
unsigned cached_map_limit(unsigned bytes, unsigned l1_data) {
    const auto budget = std::min(l1_data / 3, 32u << 10);
    return budget < 2048 ? 0 : budget / bytes;
}
bool prefer_aligned_packs(const ir::Kernel& k) {
    // Two inputs and an output dominate the cost of short elementwise
    // expressions. An unaligned 64-byte access crosses two cache lines.
    if (k.algorithm != ir::Algorithm::map || k.monad || k.broadcast || k.third != ir::Third::none ||
        k.nodes.size() > 6)
        return false;
    bool left = false, right = false;
    for (auto& node : k.nodes) {
        switch (node.op) {
        case ir::Op::left:
            left = true;
            break;
        case ir::Op::right:
            right = true;
            break;
        case ir::Op::add:
        case ir::Op::sub:
        case ir::Op::mul:
            break;
        default:
            return false;
        }
    }
    return left && right;
}

namespace {
// Visit the heavier operand first, consuming its result as soon as the
// remaining operands allow. A shared node is still computed just once.
// This changes instruction scheduling only. The operand order and each
// graph edge (including every rounding point) are immutable.
std::vector<unsigned> dependencies(const ir::Kernel& k, const std::vector<Location>& locations) {
    struct Inputs {
        unsigned count = 0;
        std::array<unsigned, 3> ids{};
    };
    std::vector<Inputs> children(k.nodes.size());
    std::vector<unsigned> pressure(k.nodes.size());
    for (unsigned i = 0; i < k.nodes.size(); ++i) {
        const auto& n = k.nodes[i];
        auto& list = children[i];
        auto insert = [&](unsigned id) {
            for (unsigned j = 0; j < list.count; ++j)
                if (list.ids[j] == id)
                    return;
            auto at = list.count++;
            while (at && pressure[id] > pressure[list.ids[at - 1]]) {
                list.ids[at] = list.ids[at - 1];
                --at;
            }
            list.ids[at] = id;
        };
        if (arity(n.op))
            insert(n.a);
        if (arity(n.op) >= 2)
            insert(n.b);
        if (arity(n.op) == 3)
            insert(n.c);
        pressure[i] = locations[i].memory ? 0u : 1u;
        for (unsigned j = 0; j < list.count; ++j)
            pressure[i] = std::max(pressure[i], pressure[list.ids[j]] + j);
    }
    // A nonrecursive postorder walk also handles long arithmetic chains.
    std::vector<unsigned> result, stack{k.result};
    std::vector<bool> emitted(k.nodes.size());
    if (k.algorithm == ir::Algorithm::iterate && k.nodes.front().op == ir::Op::right)
        stack.push_back(0);
    while (!stack.empty()) {
        auto id = stack.back();
        stack.pop_back();
        if (emitted[id])
            continue;
        auto& list = children[id];
        if (!list.count) {
            emitted[id] = true;
            result.push_back(id);
        } else {
            stack.push_back(id);
            while (list.count)
                stack.push_back(list.ids[--list.count]);
        }
    }
    return result;
}

// Allocation is also the cost test for a new order. The tree priority
// alone cannot predict when uses in a shared subgraph will end.
void assign(const ir::Kernel& k, Plan& p, std::vector<unsigned> uses) {
    using ir::Op;
    std::vector<int> free{3, 2, 1, 0};
    auto allocate = [&]() {
        if (free.empty())
            return static_cast<int>(4 + p.spills++);
        const auto id = free.back();
        free.pop_back();
        return id;
    };
    auto release = [&](unsigned t) {
        if (!--uses[t] && !p.locations[t].memory) {
            const int id = p.locations[t].id;
            if (id < 4)
                free.push_back(id);
            else
                free.insert(free.begin(), id);
        }
    };
    for (const auto i : p.order) {
        const auto& n = k.nodes[i];
        auto& dst = p.locations[i];
        if (dst.memory)
            continue;
        if (n.op <= Op::literal) {
            dst.id = allocate();
        } else {
            // Legacy SSE writes its first input. Keep the second source
            // live until a distinct destination has been chosen.
            const bool binary = arity(n.op) >= 2;
            if (n.op == Op::fma) {
                if (!p.vex)
                    throw std::logic_error("FMA needs VEX or EVEX");
                release(n.c);
            }
            if (binary && (p.vex || n.a == n.b))
                release(n.b);
            release(n.a);
            dst.id = allocate();
            if (binary && !p.vex && n.a != n.b)
                release(n.b);
        }
        if (!uses[i])
            free.push_back(dst.id);
    }
}
} // namespace

Plan floats(const ir::Kernel& k, bool avx, bool scalar) {
    using ir::Op;
    Plan p;
    p.vex = avx && !scalar;
    p.lanes = scalar ? 1 : (p.vex ? 32u : 16u) / (k.type == ir::Element::f32 ? 4u : 8u);
    p.locations.resize(k.nodes.size());
    std::vector<unsigned> uses(k.nodes.size());
    ++uses.at(k.result);
    for (unsigned i = 0; i < k.nodes.size(); ++i) {
        const auto& n = k.nodes[i];
        if (n.op <= Op::literal)
            continue;
        if (n.a >= i || (arity(n.op) >= 2 && n.b >= i) || (arity(n.op) == 3 && n.c >= i))
            throw std::logic_error("unordered arithmetic graph");
        ++uses[n.a];
        if (arity(n.op) >= 2)
            ++uses[n.b];
        if (arity(n.op) == 3)
            ++uses[n.c];
    }
    // VEX arithmetic permits an unaligned memory operand. Fold single-use
    // input loads into their consumer. Shared inputs stay resident.
    if (p.vex) {
        for (const auto& n : k.nodes) {
            if (n.op < Op::add || n.op > Op::max_second)
                continue;
            if (k.uniform(k.nodes[n.b].op))
                continue;
            // Each step consumes the previous result. A folded reload
            // of the array here would read the initial state instead.
            if (k.algorithm == ir::Algorithm::iterate && k.nodes[n.b].op == Op::right)
                continue;
            if (uses[n.b] == 1 && k.nodes[n.b].op <= Op::literal)
                p.locations[n.b].memory = true;
        }
    }

    p.order.resize(k.nodes.size());
    std::iota(p.order.begin(), p.order.end(), 0u);
    assign(k, p, uses);
    if (p.spills) {
        auto candidate = p;
        candidate.spills = 0;
        candidate.order = dependencies(k, p.locations);
        if (candidate.order.size() == k.nodes.size()) {
            assign(k, candidate, uses);
            if (candidate.spills < p.spills) {
                candidate.saved_spills = p.spills - candidate.spills;
                p = std::move(candidate);
            }
        }
    }
    p.unroll = p.lanes == 1 || p.spills ? 1 : k.nodes.size() <= 8 ? 4 : k.nodes.size() <= 20 ? 2 : 1;
    return p;
}
} // namespace hap::schedule
