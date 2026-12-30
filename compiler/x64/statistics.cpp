#include "ir/statistics.hpp"
#include "x64/generate.hpp"
#include "x64/compact_statistics.hpp"
#include <algorithm>
#include <array>
#include <cstddef>

namespace hap::x64 {
namespace {
using ir::PlanePair;
using Op = ir::ElementOp;
using Final = ir::ScalarFormula::Op;
constexpr unsigned absent = UINT32_MAX;

// Hold observations, bounds and broadcasts across the loop. Recycle a
// temporary at the last consumer, including a destructive use as the
// destination of a three-operand instruction.
struct Registers {
    std::vector<unsigned> values;
    std::vector<bool> deferred;
    unsigned inputs = absent, terms = absent, scratch = 0, live = 0;
    explicit Registers(const ir::Statistics& p) : values(p.cells.size(), absent), deferred(p.cells.size()) {
        live = unsigned(p.totals.size());
        if (p.limit() != UINT32_MAX)
            inputs = live++;
        if (std::ranges::any_of(p.totals, [](auto x) { return !x.count; }))
            terms = live++;
        scratch = live++;
        std::vector<unsigned> last(p.cells.size()), uses(p.cells.size());
        for (unsigned i = 0; i < p.cells.size(); ++i) {
            auto v = p.cells[i];
            last[i] = i;
            if (v.op == Op::constant || v.op == Op::fixed)
                values[i] = live++;
            if (v.op >= Op::add) {
                ++uses[v.a];
                last[v.a] = i;
                if (v.op != Op::abs && v.op != Op::inverse) {
                    ++uses[v.b];
                    last[v.b] = i;
                }
            }
        }
        for (auto t : p.totals)
            ++uses[t.cell];
        // A certified reduction can defer a single-use plane load to its
        // consumer. The replay path still needs registers for bound checks.
        auto load_once = [&](unsigned i) { return p.cells[i].op == Op::read && uses[i] == 1; };
        for (auto v : p.cells) {
            const bool commutes = v.op == Op::add || v.op == Op::equal || v.op == Op::both ||
                                  v.op == Op::either || v.op == Op::masked;
            if (commutes || v.op == Op::sub || v.op == Op::greater) {
                if (load_once(v.b))
                    deferred[v.b] = true;
                else if (commutes && load_once(v.a))
                    deferred[v.a] = true;
            }
        }
        const unsigned fixed = live;
        std::array<unsigned, 16> until{};
        for (unsigned i = 0; i < p.cells.size() && live <= 16; ++i) {
            if (values[i] != absent)
                continue;
            unsigned r = fixed;
            while (r < live && until[r] > i)
                ++r;
            if (r == live && ++live > 16)
                break;
            values[i] = r;
            until[r] = last[i];
        }
    }
};

// RCX points to the plane list during setup. R10, R11 and RCX then
// contain row pointers, RAX is the running element index, RDX the last
// full window start, R8 counts rows and R9 points to StatisticsFrame.
class Reductions final : public CompactStatistics {
    const ir::Statistics& plan;
    Registers regs;
    using Mode = PlanePair::Mode;
    PlanePair pair;
    Thresholds thresholds;
    bool certified = false;
    bool folded_loads = false;
    std::vector<size_t> overflow;
    static Memory frame(unsigned offset) {
        return {9, -1, 0, offset, {}};
    }
    static unsigned slot(unsigned index) {
        return unsigned(offsetof(StatisticsFrame, scalar)) + index * 8;
    }
    static Memory cell(unsigned plane, unsigned offset) {
        constexpr unsigned bases[] = {10, 11, 1};
        return {bases[plane], 0, 2, offset * 4, {}};
    }
    void include(unsigned bound, unsigned x) {
        instruction(2, 0x1e, false, regs.scratch, 0, x); // vpabsd
        regop(0xeb, 1, bound, bound, regs.scratch);
    }
    void constants() {
        for (unsigned i = 0; i < plan.cells.size(); ++i) {
            auto v = plan.cells[i];
            auto dst = regs.values[i];
            if (v.op == Op::constant) {
                if (!v.value)
                    regop(0xef, 1, dst, dst, dst);
                else
                    constant(dst, [&](unsigned) { return uint32_t(v.value); });
            }
            if (v.op == Op::fixed)
                replicate(dst, frame(unsigned(offsetof(StatisticsFrame, constants)) + 4 * v.a));
        }
    }
    void start_loop() {
        for (unsigned i = 0; i < regs.scratch; ++i)
            regop(0xef, 1, i, i, i);
        constants();
        emit({0x4c, 0x8b, 0x11});
        if (plan.planes.size() >= 2)
            emit({0x4c, 0x8b, 0x59, 8});
        if (plan.planes.size() >= 3)
            emit({0x48, 0x8b, 0x49, 16});
        emit({0x31, 0xc0, 0x48, 0x83, 0xea, 8});
    }
    void element(unsigned index, unsigned dst, bool first, unsigned offset) {
        const auto v = plan.cells[index];
        const unsigned a = v.op >= Op::add ? regs.values[v.a] : 0,
                       b = v.op >= Op::add && v.op != Op::abs && v.op != Op::inverse ? regs.values[v.b] : 0;
        const auto binary = [&](unsigned opcode) {
            if (certified && (regs.deferred[v.a] || regs.deferred[v.b])) {
                folded_loads = true;
                const bool left = regs.deferred[v.a];
                const auto load = plan.cells[left ? v.a : v.b];
                memop(opcode, 1, dst, left ? b : a, cell(load.a, load.b + offset));
            } else
                regop(opcode, 1, dst, a, b);
        };
        switch (v.op) {
        case Op::constant:
        case Op::fixed:
            break;
        case Op::read: {
            if (certified && regs.deferred[index])
                break;
            load(dst, cell(v.a, v.b + offset));
            auto y = plan.planes[v.a].index;
            if (!certified && regs.inputs != absent && (!v.b || v.b == plan.shape.columns) &&
                (!y || y == plan.shape.rows))
                include(regs.inputs, dst);
            break;
        }
        case Op::previous:
            if (first)
                load(dst, frame(offsetof(StatisticsFrame, first)));
            else
                load(dst, cell(0, offset - 1));
            break;
        case Op::add:
            binary(0xfe);
            break;
        case Op::sub:
            binary(0xfa);
            break;
        case Op::mul:
            if (plan.cells[v.a] == ir::CellOp{Op::constant, 0, 0, 2})
                regop(0xfe, 1, dst, b, b);
            else if (plan.cells[v.b] == ir::CellOp{Op::constant, 0, 0, 2})
                regop(0xfe, 1, dst, a, a);
            else
                instruction(2, 0x40, false, dst, a, b);
            break;
        case Op::abs:
            instruction(2, 0x1e, false, dst, 0, a);
            break;
        case Op::minimum:
            instruction(2, 0x39, false, dst, a, b);
            break;
        case Op::maximum:
            instruction(2, 0x3d, false, dst, a, b);
            break;
        case Op::equal:
            binary(0x76);
            break;
        case Op::greater:
            binary(0x66);
            break;
        case Op::both:
        case Op::masked:
            binary(0xdb);
            break;
        case Op::either:
            binary(0xeb);
            break;
        case Op::inverse:
            regop(0x76, 1, regs.scratch, regs.scratch, regs.scratch);
            regop(0xef, 1, dst, a, regs.scratch);
            break;
        }
    }
    void pack(bool first, bool tail, unsigned offset) {
        for (unsigned i = 0; i < plan.cells.size(); i++) {
            auto dst = regs.values[i];
            element(i, dst, first, offset);
            for (unsigned k = 0; k < plan.totals.size(); k++) {
                auto t = plan.totals[k];
                if (t.cell != i)
                    continue;
                if (!t.count)
                    include(regs.terms, dst);
                if (tail)
                    memop(0xdb, 1, regs.scratch, dst, frame(offsetof(StatisticsFrame, tail)));
                regop(t.count ? 0xfa : 0xfe, 1, k, k, tail ? regs.scratch : dst);
            }
        }
    }
    // Pair ordinary array equations only when their input projections
    // and the checked numeric domain agree. No values are trusted from
    // a prior invocation, even when both inputs were borrowed.
    void paired(unsigned first, bool tail, unsigned accumulator = 0) {
        const auto x = regs.scratch + 2, y = x + 1, t = y + 1;
        auto mask = [&](unsigned v) {
            if (tail)
                memop(0xdb, 1, v, v, frame(offsetof(StatisticsFrame, tail)));
        };
        auto absolute = [&](unsigned dst, Memory source) {
            prefix(1, 0, &source, 2, false, dst);
            byte(0x1e);
            modrm(dst, source);
        };
        if (pair.mode == Mode::products) {
            // With a zero high half and a nonnegative signed low
            // half, VPMADDWD(x,y) computes x*y in every dword.
            load(x, cell(0, first));
            load(y, cell(1, first));
            mask(x);
            mask(y);
            if (!certified) {
                regop(0xeb, 1, regs.inputs, regs.inputs, x);
                regop(0xeb, 1, regs.terms, regs.terms, y);
            }
            regop(0xf5, 1, t, x, y);
            for (unsigned j = 0; j < plan.totals.size(); ++j) {
                auto source = plan.cells[plan.totals[j].cell];
                auto value = source.op == Op::mul ? t : source.a == 0 ? x : y;
                regop(0xfe, 1, j, j, value);
            }
        } else if (pair.mode == Mode::squares) {
            // The input bound sees both absolute magnitudes, including
            // INT32_MIN. The sign of either coordinate can be discarded.
            if (certified) {
                load(x, cell(0, first));
                regop(0x72, 1, 6, x, x);
                byte(16);
                memop(0xeb, 1, x, x, cell(1, first));
            } else {
                absolute(x, cell(0, first));
                absolute(y, cell(1, first));
                regop(0xeb, 1, t, x, y);
                regop(0xeb, 1, regs.inputs, regs.inputs, t);
                regop(0x72, 1, 6, x, x);
                byte(16);
                regop(0xeb, 1, x, x, y);
            }
            regop(0xf5, 1, t, x, x);
            auto bound = regs.values[pair.threshold];
            regop(0x66, 1, x, pair.reverse ? t : bound, pair.reverse ? bound : t);
            mask(x);
            regop(0xfa, 1, accumulator, accumulator, x);
        } else {
            auto bound = regs.values[pair.threshold];
            memop(0x66, 1, x, bound, cell(pair.plane ^ 1, first));
            memop(0xdb, 1, x, x, cell(pair.plane, first));
            mask(x);
            if (!certified)
                regop(0xeb, 1, regs.terms, regs.terms, x);
            regop(0xfe, 1, accumulator, accumulator, x);
        }
    }
    // Each plane contains nonnegative signed words. In a block of
    // 4096 rows, each 16-bit lane receives at most 256 terms of 127.
    // The full product and prefix proofs have already passed.
    void compact_products() {
        if (plan.totals.size() != 3)
            return;
        unsigned total[] = {absent, absent, absent};
        for (unsigned j = 0; j < 3; ++j) {
            const auto v = plan.cells[plan.totals[j].cell];
            total[v.op == Op::mul ? 2 : v.a] = j;
        }
        if (std::ranges::find(total, absent) != std::end(total))
            return;
        emit({0x45, 0x8b});
        modrm(0, frame(offsetof(StatisticsFrame, upper)));
        emit({0x45, 0x0b});
        modrm(0, frame(offsetof(StatisticsFrame, upper) + 4));
        emit({0x41, 0x83, 0xf8, 127}); // cmp r8d,127
        auto large = branch(0x87);
        emit({0x48, 0x83, 0xfa, 56});
        auto short_row = branch(0x82);
        emit({0x48, 0x83, 0xea, 56}); // last legal 64-row start
        regop(0x75, 1, 5, 5, 5);
        regop(0x71, 1, 2, 5, 5);
        byte(15); // one signed word per lane
        auto block = bytes.size();
        emit({0x4c, 0x8d, 0x80});
        word(4096 - 64);
        emit({0x49, 0x39, 0xd0, 0x4c, 0x0f, 0x47, 0xc2}); // min(r8,rdx)
        regop(0xef, 1, 3, 3, 3);
        regop(0xef, 1, 4, 4, 4);
        auto top = bytes.size();
        for (unsigned first = 0; first < 64; first += 16) {
            for (unsigned j = 0; j < 2; ++j) {
                load(6 + j, cell(j, first));
                memop(0x6b, 1, 6 + j, 6 + j, cell(j, first + 8));
            }
            // The identical lane permutation on both sides preserves
            // every pair. No restoration of order is needed for sums.
            regop(0xf5, 1, 8, 6, 7);
            regop(0xfd, 1, 3, 3, 6);
            regop(0xfd, 1, 4, 4, 7);
            regop(0xfe, 1, total[2], total[2], 8);
        }
        emit({0x48, 0x83, 0xc0, 64, 0x4c, 0x39, 0xc0});
        resolve(branch(0x86), top);
        for (unsigned j = 0; j < 2; ++j) {
            regop(0xf5, 1, 3 + j, 3 + j, 5);
            regop(0xfe, 1, total[j], total[j], 3 + j);
        }
        emit({0x48, 0x39, 0xd0});
        resolve(branch(0x86), block);
        emit({0x48, 0x83, 0xc2, 56});
        here(short_row);
        here(large);
    }
    void loop(bool fast) {
        start_loop();
        if (certified && pair.mode == Mode::products)
            compact_products();
        const auto row = bytes.size();
        size_t short_row = 0;
        if (plan.shape.previous) {
            pack(true, false, 0);
            emit({0x48, 0x83, 0xc0, 8, 0x48, 0x39, 0xd0});
            short_row = branch(0x87);
        }
        auto group = [&](unsigned first, bool tail = false) {
            if (fast)
                paired(first, tail);
            else
                pack(false, tail, first);
        };
        const bool unroll = plan.shape.rank == 1 && (fast || plan.cells.size() <= 16);
        size_t full_groups = 0;
        if (unroll) {
            emit({0x48, 0x83, 0xea, 24});
            auto below = branch(0x82);
            emit({0x48, 0x39, 0xd0});
            auto small = branch(0x87);
            // These certified two-plane reductions need neither of
            // the running magnitude bounds, freeing three accumulators.
            const bool split = certified && (pair.mode == Mode::selected || pair.mode == Mode::squares) &&
                               regs.values[pair.threshold] == regs.scratch + 1;
            const unsigned sums[] = {0, 1, regs.scratch, regs.scratch + 3};
            if (split)
                for (auto k : sums)
                    regop(0xef, 1, k, k, k);
            auto bulk = bytes.size();
            for (unsigned j = 0; j < 4; ++j) {
                if (split)
                    paired(j * 8, false, sums[j]);
                else
                    group(j * 8);
            }
            emit({0x48, 0x83, 0xc0, 32, 0x48, 0x39, 0xd0});
            resolve(branch(0x86), bulk);
            if (split) {
                regop(0xfe, 1, 0, 0, 1);
                regop(0xfe, 1, sums[2], sums[2], sums[3]);
                regop(0xfe, 1, 0, 0, sums[2]);
            }
            here(below);
            here(small);
            emit({0x48, 0x83, 0xc2, 24, 0x48, 0x39, 0xd0});
            full_groups = branch(0x87);
        }
        auto head = bytes.size();
        group(0);
        emit({0x48, 0x83, 0xc0, 8, 0x48, 0x39, 0xd0});
        resolve(branch(0x86), head);
        if (unroll)
            here(full_groups);
        if (plan.shape.previous)
            here(short_row);
        emit({0x48, 0x83, 0xe8, 8, 0x48, 0x39, 0xd0});
        auto full = branch(0x84);
        emit({0x48, 0x89, 0xd0});
        group(0, true);
        here(full);
        if (plan.shape.rank == 2) {
            emit({0x48, 0x05});
            word(plan.shape.columns + 8);
            emit({0x49, 0x03, 0x11, 0x49, 0xff, 0xc8});
            resolve(branch(0x85), row);
        }
    }
    void collapse(unsigned src, unsigned op) {
        const auto t = regs.scratch;
        wide = true;
        instruction(3, 0x19, false, src, 0, t);
        byte(1); // vextractf128
        wide = false;
        regop(op, 1, src, src, t);
        for (auto offset : {8u, 4u}) {
            regop(0x73, 1, 3, t, src);
            byte(offset);
            regop(op, 1, src, src, t);
        }
        prefix(1, 0, nullptr, 1, false, src);
        byte(0x7e);
        byte(0xc0u | ((src & 7) << 3));
    }
    void save(unsigned offset) {
        emit({0x49, 0x89});
        modrm(0, frame(offset));
    }
    void restore(unsigned offset) {
        emit({0x49, 0x8b});
        modrm(0, frame(offset));
    }
    // The OR of nonnegative inputs bounds every term. A failed
    // signed-half check retries the full-width packed arithmetic before
    // considering ordinary source replay. RCX and RDX still refer to
    // the same two immutable inputs and last full window.
    bool width_path() const {
        return pair.mode != Mode::general || (regs.inputs != absent && regs.terms == absent);
    }
    // A conservative width covers all cells, even unused borders.
    // The usual kernel remains reachable before any row pointer moves.
    size_t classified_loop() {
        auto bound = [&](unsigned plane) {
            return frame(unsigned(offsetof(StatisticsFrame, upper)) + plane * 4);
        };
        std::vector<size_t> otherwise;
        if (regs.inputs != absent) {
            for (unsigned j = 0; j < plan.planes.size(); ++j) {
                emit({0x41});
                byte(j == 0 ? 0x8b : 0x0b); // mov/or eax,[r9+upper]
                modrm(0, bound(j));
            }
            byte(0x3d);
            word(plan.limit());
            otherwise.push_back(branch(0x87));
        }
        if (pair.mode == Mode::products || pair.mode == Mode::selected) {
            emit({0x41, 0x8b});
            modrm(0, bound(pair.mode == Mode::selected ? pair.plane : 0));
            if (pair.mode == Mode::products) {
                // Both upper bounds lie in [1,32767]. Their product
                // also bounds each marginal in a product reduction.
                emit({0x41, 0x0f, 0xaf});
                modrm(0, bound(1));
            }
            // These are rank-one observations. RDX is the entire width.
            emit({0x48, 0x0f, 0xaf, 0xc2, 0x48, 0x3d});
            word(INT32_MAX);
            otherwise.push_back(branch(0x87));
        }
        certified = true;
        loop(pair.mode != Mode::general);
        certified = false;
        auto complete = branch(0);
        for (auto j : otherwise)
            here(j);
        return complete;
    }
    size_t thresholds_loop() {
        auto otherwise = count_groups(thresholds);
        certified = true;
        // Fewer than sixteen unconsumed dwords remain. At most one
        // full group and one overlapping masked group are required.
        emit({0x48, 0x39, 0xd0}); // cmp rax,rdx
        auto exact = branch(0x84);
        constants();
        emit({0x48, 0x83, 0xea, 8, 0x48, 0x39, 0xd0});
        auto partial = branch(0x87);
        pack(false, false, 0);
        emit({0x48, 0x39, 0xd0});
        auto complete = branch(0x84);
        here(partial);
        emit({0x48, 0x89, 0xd0});
        pack(false, true, 0);
        here(complete);
        here(exact);
        certified = false;
        auto done = branch(0);
        for (auto j : otherwise)
            here(j);
        return done;
    }
    void observations() {
        if (thresholds.size) {
            auto done = thresholds_loop();
            loop(false);
            if (regs.inputs != absent) {
                collapse(regs.inputs, 0xeb);
                save(offsetof(StatisticsFrame, input_bits));
            }
            here(done);
            return;
        }
        auto classified = width_path() ? classified_loop() : 0;
        loop(pair.mode != Mode::general);
        size_t retry = 0;
        if (pair.mode == Mode::products) {
            collapse(regs.inputs, 0xeb);
            emit({0x41, 0x89, 0xc0});
            collapse(regs.terms, 0xeb);
            emit({0x41, 0x89, 0xc2, 0x44, 0x09, 0xc0, 0x3d});
            word(32767);
            retry = branch(0x87);
            save(offsetof(StatisticsFrame, input_bits));
            // (boundX | boundY) + boundX*boundY covers the two
            // marginal sums, even when either column is entirely zero.
            emit({0x45, 0x0f, 0xaf, 0xc2, 0x44, 0x01, 0xc0});
            save(offsetof(StatisticsFrame, term_bits));
        } else if (pair.mode == Mode::selected) {
            collapse(regs.terms, 0xeb);
            emit({0x85, 0xc0});
            retry = branch(0x88);
            save(offsetof(StatisticsFrame, term_bits));
        }
        size_t done = 0;
        if (retry) {
            done = branch(0);
            here(retry);
            emit({0x48, 0x83, 0xc2, 8});
            wide = true;
            loop(false);
        }
        if (regs.inputs != absent) {
            collapse(regs.inputs, 0xeb);
            save(offsetof(StatisticsFrame, input_bits));
        }
        if (regs.terms != absent) {
            collapse(regs.terms, 0xeb);
            save(offsetof(StatisticsFrame, term_bits));
        }
        if (retry)
            here(done);
        if (classified)
            here(classified);
    }
    void combine() {
        for (unsigned i = 0; i < plan.answer.size(); ++i) {
            auto v = plan.answer[i];
            switch (v.op) {
            case Final::value:
                collapse(v.a, 0xfe);
                emit({0x48, 0x63, 0xc0});
                break;
            case Final::literal:
                emit({0x48, 0xc7, 0xc0});
                word(uint32_t(v.value));
                break;
            case Final::parameter:
                restore(offsetof(StatisticsFrame, parameter));
                break;
            case Final::add:
            case Final::sub:
            case Final::mul:
                restore(slot(v.a));
                if (v.op == Final::mul)
                    emit({0x49, 0x0f, 0xaf});
                else {
                    byte(0x49);
                    byte(v.op == Final::add ? 0x03 : 0x2b);
                }
                modrm(0, frame(slot(v.b)));
                overflow.push_back(branch(0x80));
                break;
            }
            save(slot(i + 1 == plan.answer.size() ? 0 : i));
        }
        emit({0xb8, 1, 0, 0, 0});
        if (!overflow.empty()) {
            auto ok = branch(0);
            for (auto fail : overflow)
                here(fail);
            emit({0x31, 0xc0});
            here(ok);
        }
    }

  public:
    Reductions(obj::Image& os, const ir::Statistics& p)
        : CompactStatistics(os), plan(p), regs(p), pair(p), thresholds(p) {
        regs.live = std::max(regs.live, thresholds.registers());
        if (pair.mode != Mode::general)
            regs.live = std::max(regs.live, regs.scratch + 5);
        if (pair.format(p) != StatisticsFormat::native)
            regs.live = std::max(regs.live, 10u);
    }
    void write(const std::string& symbol, Target target, Report& report) {
        auto begin = start(symbol);
        if (!target.avx2 || target.scalar || regs.live > 16) {
            emit({0x31, 0xc0, 0xc3});
            finish();
            report.details.push_back(symbol + "  ordered fallback");
            return;
        }
        std::vector<obj::RegisterSave> saves;
        unsigned stack = 0;
        uint8_t end = 0;
        vex = true;
        if (regs.live > 6) {
            stack = (regs.live - 6) * 16 + 8;
            adjust(stack, true);
            end = uint8_t(bytes.size() - begin);
            for (unsigned r = 6; r < regs.live; r++) {
                auto offset = (r - 6) * 16;
                memop(0x7f, 2, r, 0, Memory::stack(offset));
                saves.push_back({r, unsigned(bytes.size() - begin), offset});
            }
        }
        wide = true;
        auto compact = compact_columns(plan, pair);
        observations();
        if (compact)
            here(compact);
        combine();
        clear_high();
        wide = false;
        for (auto it = saves.rbegin(); it != saves.rend(); ++it)
            memop(0x6f, 2, it->reg, 0, Memory::stack(it->offset));
        if (stack)
            adjust(stack, false);
        byte(0xc3);
        finish();
        if (stack)
            image.frame(symbol, bytes.size() - begin, end, stack, saves);
        report.avx = report.avx2 = true;
        report.details.push_back(symbol + "  AVX2 observations, registers=" + std::to_string(regs.live) +
                                 pair.description() + (width_path() ? ", conversion width proof" : "") +
                                 (compact ? ", compact input columns" : "") +
                                 (folded_loads ? ", fused plane loads" : "") +
                                 (thresholds.size ? ", packed threshold counts" : "") +
                                 (thresholds.reflected() ? ", shared reflection" : "") +
                                 (thresholds.bands ? ", interval preimage" : "") +
                                 " bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::Statistics& plan, Target target,
                 Report& report) {
    Reductions(image, plan).write(symbol, target, report);
}
} // namespace hap::x64
