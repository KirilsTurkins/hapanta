#include "x64/loops/schedule.hpp"
#include "ir/coverage.hpp"
#include "x64/loops/conditional.hpp"

namespace hap::x64::loops {
namespace {
class Kernel final : public Conditional {
    using enum Op;
    using Type = loop::Element;
    const ir::LoopPlan& plan;
    const std::vector<ir::LoopStep>& code;
    const Schedule live;
    static constexpr Reg available[] = {r8, r9, r10, r11, bx, si, di, bp, r12, r13};
    static constexpr unsigned capacity = unsigned(std::size(available));

    struct Block {
        Id id;
        size_t begin;
        std::vector<size_t> exits;
    };
    std::vector<Block> blocks;
    unsigned scratch_count = 4;

    unsigned spills() const {
        return std::max(capacity, live.slots) - capacity;
    }
    int32_t fuel() const {
        return scale_offset(unsigned(live.scales.size()));
    }
    int32_t scale_offset(unsigned index) const {
        return int32_t((spills() + index) * 8);
    }
    Reg location(Id id) const {
        auto slot = live.values[id].slot;
        return slot < capacity ? available[slot] : none;
    }
    int32_t offset(Id id) const {
        return int32_t((live.values[id].slot - capacity) * 8);
    }

    void materialize(Reg r, Id id) {
        auto v = code[id];
        if (v.op == literal) {
            if (!v.value)
                zero(r);
            else
                imm(r, uint64_t(v.value));
        } else if (auto src = location(id); src != none)
            mov(r, src);
        else
            load(r, sp, offset(id));
    }
    Reg use(Id id, Reg scratch) {
        if (auto r = location(id); r != none && code[id].op != literal)
            return r;
        materialize(scratch, id);
        return scratch;
    }
    Reg destination(Id id) const {
        auto r = location(id);
        return r == none ? ax : r;
    }
    void save(Id id, Reg r) {
        if (auto dst = location(id); dst != none)
            mov(dst, r);
        else
            store(r, sp, offset(id));
    }
    // Materialize a local or a copy in its final register. Only an
    // actual memory-to-memory transfer needs a scratch register.
    void transfer(Id to, Id from) {
        if (code[from].op != literal && live.values[to].slot == live.values[from].slot)
            return;
        if (auto dst = location(to); dst != none)
            materialize(dst, from);
        else
            store(use(from, ax), sp, offset(to));
    }
    bool small(Id id) const {
        auto v = code[id];
        return v.op == literal && v.value >= INT32_MIN && v.value <= INT32_MAX;
    }
    void test(Id id) {
        auto r = use(id, cx);
        rr(0x85, r, r);
    }
    void compare(Reg left, Id id) {
        if (small(id))
            cmp(left, int32_t(code[id].value));
        else
            rr(0x39, left, use(id, dx));
    }
    void cmov(uint8_t condition, Reg dst, Reg src) {
        rex(true, dst, src);
        byte(0x0f);
        byte(0x40 + (condition & 15));
        byte(0xc0 + ((dst & 7) << 3) + (src & 7));
    }
    uint8_t test_result(Id i) {
        auto id = code[i].a;
        if (!live.facts[i].fused) {
            test(id);
            return 0x85;
        }
        auto condition = code[id];
        compare(use(condition.a, ax), condition.b);
        static constexpr uint8_t jump[] = {0x84, 0x85, 0x8c, 0x8e, 0x8f, 0x8d};
        return jump[unsigned(condition.op) - unsigned(equal)];
    }
    void predicate(Id i) {
        const auto v = code[i];
        auto left = use(v.a, ax);
        compare(left, v.b);
        static constexpr uint8_t conditions[] = {0x94, 0x95, 0x9c, 0x9e, 0x9f, 0x9d};
        emit({0x0f, conditions[unsigned(v.op) - unsigned(equal)], 0xc0, 0x0f, 0xb6, 0xc0});
        save(i, ax);
    }
    // M = ceil(k * S / n), S = 2^52. For i < n <= 2^26,
    // 0 <= i*(M*n - k*S) < n^2 <= S, so no fractional part
    // can round up into another bucket. i*M < k*S + n fits
    // in 64 bits for k <= 4095. Low product and shift suffice.
    static constexpr unsigned precision = 52;
    static_assert(loop::fuel <= (uint64_t{1} << (precision / 2)));
    void division(Id i) {
        if (auto index = live.facts[i].bucket_index) {
            auto dst = destination(i);
            materialize(dst, index);
            rex(true, dst, sp);
            emit({0x0f, 0xaf});
            IntegerCode::address(dst, sp, scale_offset(live.scale_slot[i]));
            shift(dst, 5, precision);
            save(i, dst);
            return;
        }
        auto v = code[i];
        materialize(ax, v.a);
        if (!live.facts[i].proved) {
            rr(0x85, ax, ax);
            reject(0x88);
        }
        auto b = code[v.b];
        if (small(v.b) && b.value > 0 && std::has_single_bit(uint64_t(b.value))) {
            if (v.op == quotient)
                shift(ax, 5, std::countr_zero(uint64_t(b.value)));
            else
                arithmetic(4, ax, int32_t(b.value - 1));
            save(i, ax);
            return;
        }
        auto divisor = use(v.b, cx);
        if (!live.facts[i].proved && (b.op != literal || b.value <= 0)) {
            rr(0x85, divisor, divisor);
            reject(0x8e);
        }
        zero(dx);
        rex(true, 0, divisor);
        byte(0xf7);
        byte(0xf0 + (divisor & 7));
        save(i, v.op == quotient ? ax : dx);
    }
    void binary(Id i) {
        auto v = code[i];
        auto dst = destination(i);
        materialize(dst, v.a);
        if (v.op == minimum || v.op == maximum) {
            auto right = use(v.b, cx);
            rr(0x39, dst, right);
            cmov(v.op == minimum ? 0x8f : 0x8c, dst, right);
        } else if (v.op == mul) {
            if (small(v.b)) {
                auto factor = code[v.b].value;
                if (factor == 2)
                    rr(0x01, dst, dst);
                else {
                    bool compact = factor >= -128 && factor <= 127;
                    rex(true, dst, dst);
                    byte(compact ? 0x6b : 0x69);
                    byte(0xc0 + 9 * (dst & 7));
                    if (compact)
                        byte(unsigned(factor));
                    else
                        word(uint32_t(factor));
                }
            } else {
                auto right = use(v.b, cx);
                rex(true, dst, right);
                emit({0x0f, 0xaf});
                byte(0xc0 + ((dst & 7) << 3) + (right & 7));
            }
            if (!live.facts[i].proved)
                reject(0x80);
        } else {
            unsigned operation = v.op == Op::add   ? 0
                                 : v.op == Op::sub ? 5
                                 : v.op == bit_and ? 4
                                 : v.op == bit_or  ? 1
                                                   : 6;
            if (small(v.b))
                arithmetic(operation, dst, int32_t(code[v.b].value));
            else
                rr(1 + 8 * operation, dst, use(v.b, cx));
            if (!live.facts[i].proved && (v.op == Op::add || v.op == Op::sub))
                reject(0x80);
        }
        save(i, dst);
    }
    void access(Id i) {
        auto v = code[i];
        auto base = use(v.a, cx);
        auto proof = live.facts[i];
        auto at = use(proof.index, dx);
        auto d = proof.displacement;
        unsigned port = unsigned(code[v.a].value);
        if (!proof.proved && code[v.b].op != range) {
            operand(0x3b, at, ports, int32_t(port * 16 + 8), none, 0, true);
            reject(0x83);
        }
        auto type = plan.element(port);
        if (v.op == read) {
            auto dst = destination(i);
            if (type == Type::i32)
                operand(0x63, dst, base, d, at, 2 + proof.scale, true);
            else if (type == Type::u8 || type == Type::flag) {
                rex(false, dst, base, at);
                emit({0x0f, 0xb6});
                IntegerCode::address(dst, base, d, at, proof.scale);
            } else
                load(dst, base, d, at, 3);
            save(i, dst);
        } else {
            auto src = use(v.c, ax);
            if (type == Type::i32)
                store32(src, base, d, at, 2 + proof.scale);
            else if (type == Type::u8 || type == Type::flag) {
                rex(false, src, base, at, true);
                byte(0x88);
                IntegerCode::address(src, base, d, at, proof.scale);
            } else
                store(src, base, d, at, 3);
        }
    }
    void bounds(Id i, Reg n) {
        // Reject negative extents and requests too large to execute
        // without yielding to the ordinary language's control path.
        cmp(n, int32_t(loop::fuel));
        reject(0x87);
        for (unsigned bits = live.checked[i]; bits; bits &= bits - 1) {
            auto index = std::countr_zero(bits);
            operand(0x3b, n, ports, index * 16 + 8, none, 0, true);
            reject(0x87);
        }
    }
    // At entry a local still holds its initial value unless an earlier
    // assignment or enclosing back edge could have changed it. Limit
    // this proof to the straight part of the current iteration.
    proof::Interval initial(Id id, Id before) const {
        if (code[id].op != local || id >= before)
            return {};
        for (Id j = id + 1; j < before; ++j) {
            const auto& v = code[j];
            if (v.op == range || v.op == repeat || (v.op == assign && v.a == id))
                return {};
        }
        return live.facts[code[id].a].bounds;
    }
    void conditional_fold(const Gate& g, const std::string& label, Report& report) {
        const auto i = g.begin;
        auto n = use(code[i].a, dx);
        auto state = location(g.state), count = location(g.counter);
        auto x = location(g.tests), y = location(g.replacements);
        bounds(i, n);
        // Every replacement is an i32. Only the initial state can
        // require an extra guard before a signed dword comparison.
        if (!initial(g.state, i).inside(proof::Interval::of(Type::i32))) {
            rex(true, ax, state);
            byte(0x63);
            byte(0xc0u + (state & 7));
            rr(0x39, ax, state);
            reject(0x85);
        }
        // Each update contributes at most one to the counter and
        // bounds() has already established n <= fuel.
        const auto origin = initial(g.counter, i);
        if (origin.hi > INT64_MAX - int64_t(loop::fuel)) {
            mov(ax, count);
            rr(0x01, ax, n);
            reject(0x80);
        }
        std::optional<int32_t> fixed;
        if (origin.known() && origin.lo >= INT32_MIN && origin.hi <= INT32_MAX - 6)
            fixed = int32_t(origin.lo);
        auto input_mask = [&](Id id) -> uint32_t {
            const auto port = unsigned(code[id].value);
            return port < plan.inputs.size() && plan.inputs[port].rank == 1 ? uint32_t{1} << port : 0;
        };
        // Closed form and unit-step addressing need all three scratch
        // registers. An extent in a scratch register keeps the ordinary path.
        auto right = n == dx || n == state || n == count ? 0u : input_mask(g.replacements);
        const bool seek = updates(n, x, y, state, count, g.skip, fixed, input_mask(g.tests), right);
        report.details.push_back(label + "  bounded conditional updates, adaptive branch layout" +
                                 (right ? ", unit progressions, direct block cursors" : "") +
                                 (seek ? ", seek to next candidate" : ""));
    }
    void open_range(Id i) {
        auto n = use(code[i].a, cx);
        bounds(i, n);
        auto dst = destination(i);
        zero(dst);
        save(i, dst);
        rr(0x85, n, n);
        auto skip = branch(0x84);
        // The zero-iteration edge skips this computation, including
        // the division. Unselected rows need no per-lane updates.
        for (unsigned slot = 0; slot < live.scales.size(); ++slot) {
            auto scale = live.scales[slot];
            if (scale.index != i)
                continue;
            imm(ax, (uint64_t(scale.bins) << precision) - 1);
            zero(dx);
            auto count = use(code[i].a, cx);
            rex(true, 0, count);
            byte(0xf7);
            byte(0xf0 + (count & 7));
            IntegerCode::add(ax, 1);
            store(ax, sp, scale_offset(slot));
        }
        blocks.push_back({i, bytes.size(), {skip}});
    }
    void close() {
        for (auto j : blocks.back().exits)
            here(j);
        blocks.pop_back();
    }
    // The least significant invalid byte cannot be masked by a
    // borrow or carry from a valid predecessor. Once all lie in 0..9,
    // a multiply combines each pair, then another combines hundreds.
    void decimal(Id i) {
        auto group = live.digits[i];
        auto base = use(group.base, cx);
        auto index = use(group.index, dx);
        const bool pair = group.width == 2;
        if (pair) {
            rex(false, ax, base, index);
            emit({0x0f, 0xb7});
            IntegerCode::address(ax, base, group.displacement, index, group.shift);
        } else
            load32(ax, base, group.displacement, index, group.shift);
        if (group.binary) {
            save(i, ax);
            return;
        }
        auto lanes = pair ? 0x0101u : 0x01010101u;
        if (group.bias) {
            byte(0x2d);
            word(lanes * group.bias);
        }
        operand(0x8d, cx, ax, int32_t(lanes * 118));
        rr(0x09, cx, ax, false);
        emit({0xf7, 0xc1});
        word(lanes * 128);
        reject(0x85);
        emit({0x69, 0xc0});
        word(2561);
        shift(ax, 5, 8, false);
        byte(0x25);
        word(pair ? 0xff : 0x00ff00ffu);
        if (!pair) {
            emit({0x69, 0xc0});
            word((100u << 16) + 1);
            shift(ax, 5, 16, false);
        }
        save(i, ax);
    }
    void step(Id i) {
        if (live.digits[i].width > 1) {
            decimal(i);
            return;
        }
        const auto v = code[i];
        switch (v.op) {
        case literal:
            break;
        case address:
        case field: {
            auto dst = destination(i);
            load(dst, ports, int32_t(v.value * 16 + (v.op == field ? 8 : 0)));
            save(i, dst);
            break;
        }
        case span:
        case aggregate:
        case successor:
        case gcd_sum: {
            for (unsigned n = 0; n < scratch_count; ++n)
                if (live.preserved[i] & (1u << n))
                    store(available[n], sp, fuel() + 8 + int32_t(n) * 8);
            if (v.op == span) {
                materialize(ax, v.a);
                if (v.b)
                    materialize(cx, v.b);
                if (v.c)
                    materialize(dx, v.c);
                byte_span(plan.spans.at(size_t(v.value)));
            } else if (v.op == successor) {
                materialize(cx, v.b);
                materialize(dx, v.c);
                successor_power(int32_t(code[v.a].value) * 16,
                                int32_t(plan.inputs.size() + size_t(v.value)) * 16);
            } else if (v.op == aggregate) {
                const auto& op = plan.aggregates.at(size_t(v.value));
                observe(int32_t(code[v.a].value) * 16, int32_t(code[v.b].value) * 16,
                        int32_t(code[v.c].value) * 16, int32_t(plan.inputs.size() + op.memory) * 16, op);
            } else
                divisors(int32_t(code[v.a].value) * 16, int32_t(code[v.b].value) * 16);
            for (unsigned n = 0; n < scratch_count; ++n)
                if (live.preserved[i] & (1u << n))
                    load(available[n], sp, fuel() + 8 + int32_t(n) * 8);
            save(i, ax);
            break;
        }
        case read:
        case write:
            access(i);
            break;
        case Op::add:
        case Op::sub:
        case mul:
        case bit_and:
        case bit_or:
        case bit_xor:
        case minimum:
        case maximum:
            binary(i);
            break;
        case quotient:
        case residue:
            division(i);
            break;
        case equal:
        case ne:
        case lt:
        case le:
        case gt:
        case ge:
            predicate(i);
            break;
        case choose: {
            auto dst = destination(i);
            materialize(dst, v.b);
            auto no = use(v.c, dx);
            test(v.a);
            cmov(0x84, dst, no);
            save(i, dst);
            break;
        }
        case narrow32: {
            if (live.facts[i].proved) {
                transfer(i, v.a);
                break;
            }
            auto src = use(v.a, cx);
            auto dst = destination(i);
            rex(true, dst, src);
            byte(0x63);
            byte(0xc0 + ((dst & 7) << 3) + (src & 7));
            rr(0x39, src, dst);
            reject(0x85);
            save(i, dst);
            break;
        }
        case narrow8: {
            if (live.facts[i].proved) {
                transfer(i, v.a);
                break;
            }
            auto src = use(v.a, cx);
            cmp(src, 255);
            reject(0x87);
            save(i, src);
            break;
        }
        case local:
        case copy:
            transfer(i, v.a);
            break;
        case assign:
            transfer(v.a, v.b);
            break;
        case check:
            reject(test_result(i) ^ 1);
            break;
        case range:
            open_range(i);
            break;
        case next: {
            auto& loop = blocks.back();
            auto r = use(loop.id, ax);
            IntegerCode::add(r, 1);
            save(loop.id, r);
            compare(r, code[loop.id].a);
            resolve(branch(0x82), loop.begin);
            close();
            break;
        }
        case when: {
            blocks.push_back({i, 0, {branch(test_result(i) ^ 1)}});
            break;
        }
        case otherwise: {
            auto skip = branch(0);
            close();
            blocks.push_back({i, 0, {skip}});
            break;
        }
        case end:
            close();
            break;
        case repeat:
            blocks.push_back({i, bytes.size(), {}});
            break;
        case leave_if:
            for (auto it = blocks.rbegin(); it != blocks.rend(); ++it)
                if (code[it->id].op == repeat) {
                    it->exits.push_back(branch(test_result(i)));
                    break;
                }
            break;
        case again:
            rex(true, 0, sp);
            byte(0xff);
            IntegerCode::address(1, sp, fuel());
            reject(0x84);
            resolve(branch(0), blocks.back().begin);
            close();
            break;
        case publish:
            store(use(v.a, ax), results, int32_t(8 * v.value));
            break;
        default:
            throw std::logic_error("unverified loop operation");
        }
    }

  public:
    Kernel(obj::Image& os, const ir::LoopPlan& p)
        : Conditional(os), plan(p), code(p.code), live(p, capacity) {}
    void generate(const std::string& label, Target target, Report& report) {
        static_assert(sizeof(loop::Port) == 16);
        if (auto written = ir::written_prefixes(plan))
            report.details.push_back(
                label + "  fully written byte prefixes=" + std::to_string(std::popcount(written)));
        std::vector<Reg> preserved = {ports, results};
        if (std::ranges::any_of(plan.aggregates, [](const auto& a) { return a.extended(); }) ||
            std::ranges::any_of(plan.spans, [](auto& op) { return op.run_codec(); }))
            scratch_count = capacity;
        const bool power = std::ranges::any_of(code, [](auto x) { return x.op == Op::successor; });
        if (power)
            scratch_count =
                std::max(scratch_count, target.avx2 && !target.scalar && target.l1_data_bytes ? 9u : 6u);
        for (unsigned i = 4; i < std::min(std::max(live.slots, scratch_count), capacity); ++i)
            preserved.push_back(available[i]);
        const bool gcd = std::ranges::any_of(code, [](auto x) { return x.op == Op::gcd_sum; });
        bool algorithms = gcd || power || !plan.aggregates.empty() || !plan.spans.empty();
        vex = algorithms && target.avx2 && !target.scalar;
        data_cache = target.l1_data_bytes;
        outer_cache = target.l2_bytes;
        if (power) {
            report.details.push_back(label + "  functional power with cycle detection" +
                                     (vex && data_cache
                                          ? ", parallel orbit substitution and packed composition through " +
                                                std::to_string(data_cache / 1024) + " KiB L1"
                                          : ""));
        }
        for (auto& q : plan.aggregates) {
            if (q.kind == ir::Aggregate::Kind::neighbors) {
                report.details.push_back(
                    label + "  checked min-plus rows, dynamic degree" +
                    (vex && data_cache
                         ? ", independent reads through " + std::to_string(data_cache / 1024) + " KiB L1"
                         : ""));
            }
            if (q.kind == ir::Aggregate::Kind::queues)
                report.details.push_back(label + "  adaptive FIFO dispatch, combined immediate deliveries");
            if (vex && q.kind == ir::Aggregate::Kind::joint)
                report.details.push_back(label + "  AVX2 joint histogram, " +
                                         std::to_string(q.groups.classes) + " classes, " +
                                         std::to_string(q.groups.shift()) + " count bits");
            if (q.kind == ir::Aggregate::Kind::indexed || q.kind == ir::Aggregate::Kind::reindexed ||
                q.kind == ir::Aggregate::Kind::grouped_max)
                report.details.push_back(label + "  checked column widths for indexing");
            if (data_cache && q.kind == ir::Aggregate::Kind::reindexed)
                report.details.push_back(label + "  private index width from L1 capacity");
            if (vex && q.kind == ir::Aggregate::Kind::grouped_max)
                report.details.push_back(label + "  independent half-width bucket totals");
            if (vex && q.kind == ir::Aggregate::Kind::indexed && outer_cache)
                report.details.push_back(label + "  validated independent loads through L2, " +
                                         std::to_string(outer_cache / 1024) + " KiB, gather beyond");
        }
        if (!live.scales.empty())
            report.details.push_back(label + "  exact bucket scales=" + std::to_string(live.scales.size()));
        enter(label, preserved,
              8 * (spills() + unsigned(live.scales.size()) +
                   (algorithms ? 1u + scratch_count : unsigned(plan.recursive))),
              vex ? (!plan.aggregates.empty()     ? 15
                     : gcd || !plan.spans.empty() ? 10
                                                  : 6)
                  : 0);
        if (vex)
            report.avx = report.avx2 = true;
        if (vex && target.popcnt &&
            std::ranges::any_of(plan.spans, [](auto& op) { return op.packed_runs(); })) {
            population = report.popcnt = true;
            report.details.push_back(label + "  AVX2 run boundaries, POPCNT");
        }
        if (gcd) {
            report.details.push_back(label +
                                     (vex ? "  AVX2 binary gcd reduction" : "  checked gcd reduction"));
        }
        mov(ports, cx);
        mov(results, dx);
        if (plan.recursive) {
            imm(ax, loop::fuel);
            store(ax, sp, fuel());
        }
        if (live.covered)
            report.details.push_back(label + "  shared extent checks=" + std::to_string(live.covered));
        if (live.reclaimed)
            report.details.push_back(label + "  reclaimed loop slots=" + std::to_string(live.reclaimed));
        auto gate = live.gates.begin();
        for (unsigned i = 1; i < code.size(); ++i) {
            if (gate != live.gates.end() && gate->begin == i) {
                conditional_fold(*gate, label, report);
                i = gate->end;
                ++gate;
                continue;
            }
            if (!live.values[i].omit)
                step(i);
        }
        imm(ax, 1);
        auto done = branch(0);
        for (auto j : rejected)
            here(j);
        zero(ax);
        here(done);
        clear_high();
        auto count = leave();
        auto safe = std::ranges::count_if(live.facts, [](const auto& x) { return x.proved; });
        unsigned branches = 0, pairs = 0, quads = 0, scaled = 0, words = 0;
        for (Id i = 1; i < code.size(); ++i)
            if (!live.values[i].omit) {
                branches += unsigned(live.facts[i].fused);
                scaled += unsigned(live.facts[i].scale > 0);
                if (live.digits[i].binary) {
                    words += unsigned(live.digits[i].width > 1);
                    continue;
                }
                pairs += unsigned(live.digits[i].width == 2);
                quads += unsigned(live.digits[i].width == 4);
            }
        if (scaled || words)
            report.details.push_back(label + "  scaled addresses=" + std::to_string(scaled) +
                                     ", little-endian reads=" + std::to_string(words));
        if (pairs || quads)
            report.details.push_back(label + "  adjacent decimal fields, pairs=" + std::to_string(pairs) +
                                     ", quartets=" + std::to_string(quads));
        unsigned affine = 0;
        for (auto& f : live.facts)
            affine += unsigned(f.proved && f.linear);
        if (affine)
            report.details.push_back(label + "  affine bounds=" + std::to_string(affine));
        if (safe || branches)
            report.details.push_back(label + "  range proofs=" + std::to_string(safe) +
                                     ", direct branches=" + std::to_string(branches));
        report.details.push_back(label + "  native loop, " + std::to_string(std::min(live.slots, capacity)) +
                                 " registers, " + std::to_string(spills()) +
                                 " spills, bytes=" + std::to_string(count));
    }
};
} // namespace
} // namespace hap::x64::loops
namespace hap::x64 {
void emit_native(obj::Image& image, const std::string& symbol, const ir::LoopPlan& plan, Target target,
                 Report& report) {
    loops::Kernel(image, plan).generate(symbol, target, report);
}
} // namespace hap::x64
