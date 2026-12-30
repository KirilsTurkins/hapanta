#include "ir/cyclic_count.hpp"
#include "x64/generate.hpp"
#include "x64/int_pack.hpp"

#include <algorithm>
#include <utility>

namespace hap::x64 {
namespace {
// For translations S, two output packets a distance d apart read S and
// S+d. Their intersection contributes the same XOR to both. Factor it
// before emitting any instructions. Require a whole number of packets
// between the two starts so a batch covers [0,2d) exactly once.
struct Overlap {
    unsigned distance = 0;
    std::vector<unsigned> common, first, second;
};
Overlap choose_overlap(const std::vector<unsigned>& offsets, unsigned lanes) {
    Overlap best;
    for (unsigned d = lanes; d <= 32; d += lanes) {
        Overlap pair;
        pair.distance = d;
        for (auto v : offsets) {
            if (v >= d && std::ranges::binary_search(offsets, v - d))
                pair.common.push_back(v);
            else
                pair.first.push_back(v);
            if (!std::ranges::binary_search(offsets, v + d))
                pair.second.push_back(v + d);
        }
        // Prefer the most reused loads, breaking ties in favor of a
        // smaller loop. Bound expansion by one maximal ordinary packet.
        const auto reused = pair.common.size();
        if (reused >= 2 && reused > best.common.size() && (d / lanes) * (2 * offsets.size() - reused) <= 32)
            best = std::move(pair);
    }
    return best;
}

// rcx is the first cell, rdx the output count. The caller supplies
// the proved lookahead even at the circular seam.
class Counter : public IntPack {
    const ir::CyclicCount& plan;
    Memory input(unsigned offset) const {
        const unsigned scale = plan.words ? 2 : 0;
        return {1, 0, scale, offset << scale, {}};
    }
    // YMM3 holds the comparison value, YMM2 is scratch. A nonzero
    // seed register supplies the common parity without a register copy.
    void parity(const std::vector<unsigned>& offsets, unsigned start, unsigned dst, unsigned seed = 0) {
        for (auto offset : offsets) {
            const auto source = input(start + offset);
            const unsigned v = seed ? 2 : dst;
            if (vex && plan.words)
                memop(0x76, 1, v, 3, source); // vpcmpeqd
            else if (vex && seed) {
                memop(0xef, 1, dst, seed, source);
                seed = dst;
                continue;
            } else {
                load(v, source);
                if (plan.words)
                    regop(0x76, 1, v, v, 3);
            }
            if (seed)
                regop(0xef, 1, dst, seed, 2);
            seed = dst;
        }
    }
    void accumulate(unsigned counter) {
        if (plan.words)
            regop(0xfa, 1, counter, counter, 1); // subtract 0 or -1
        else {
            regop(0xf6, 1, 1, 1, 3); // psadbw on canonical 0/1 bytes
            regop(0xfe, 1, counter, counter, 1);
        }
    }
    template <class Body> void batches(unsigned count, Body body) {
        // Both packet sizes and paired batches fit a signed byte.
        const auto compare = [&] {
            emit({0x48, 0x83, 0xfa});
            byte(count);
        };
        compare();
        auto short_input = branch(0x82);
        auto loop = bytes.size();
        body();
        add_index(count);
        emit({0x48, 0x83, 0xea});
        byte(count);
        compare();
        resolve(branch(0x83), loop);
        here(short_input);
    }
    void collapse() {
        if (wide) {
            instruction(3, 0x19, false, 0, 0, 1);
            byte(1);
            wide = false;
            regop(0xfe, 1, 0, 0, 1);
        }
        for (unsigned n : {8u, 4u}) {
            if (vex) {
                regop(0x73, 1, 3, 1, 0);
            } else {
                copy(1, 0);
                regop(0x73, 1, 3, 0, 1);
            }
            byte(n);
            regop(0xfe, 1, 0, 0, 1);
        }
        emit({0x66, 0x41, 0x0f, 0x7e, 0xc0}); // movd r8d,xmm0
        if (vex)
            emit({0xc5, 0xf8, 0x77});
    }
    void tail() {
        emit({0x48, 0x85, 0xd2});
        auto done = branch(0x84);
        const auto loop = bytes.size();
        emit({0x45, 0x31, 0xc9});
        for (auto offset : plan.offsets) {
            if (plan.words) {
                emit({0x81});
                modrm(7, input(offset));
                word(plan.equal);
                emit({0x41, 0x0f, 0x94, 0xc2, 0x45, 0x30, 0xd1}); // xor r9b,sete
            } else {
                emit({0x44, 0x32});
                modrm(1, input(offset));
            }
        }
        emit({0x4d, 0x01, 0xc8});
        add_index(1);
        emit({0x48, 0xff, 0xca});
        resolve(branch(0x85), loop);
        here(done);
        emit({0x4c, 0x89, 0xc0});
    }

  public:
    Counter(obj::Image& os, const ir::CyclicCount& p) : IntPack(os), plan(p) {}
    void write(const std::string& symbol, Target target, Report& report) {
        auto begin = start(symbol);
        emit({0x31, 0xc0});
        unsigned lanes = 1;
        Overlap pair;
        if (!plan.offsets.empty()) {
            if (!target.scalar) {
                wide = vex = target.avx2;
                lanes = (wide ? 32u : 16u) / (plan.words ? 4 : 1);
                if (vex)
                    report.avx = report.avx2 = true;
                regop(0xef, 1, 0, 0, 0);
                if (plan.equal)
                    constant(3, [&](unsigned) { return plan.equal; });
                else
                    regop(0xef, 1, 3, 3, 3);
                if (vex)
                    pair = choose_overlap(plan.offsets, lanes);
                if (pair.distance) {
                    regop(0xef, 1, 5, 5, 5);
                    batches(2 * pair.distance, [&] {
                        for (unsigned i = 0; i < pair.distance; i += lanes) {
                            parity(pair.common, i, 4);
                            parity(pair.first, i, 1, 4);
                            accumulate(0);
                            parity(pair.second, i, 1, 4);
                            accumulate(5);
                        }
                    });
                    regop(0xfe, 1, 0, 0, 5);
                }
                batches(lanes, [&] {
                    parity(plan.offsets, 0, 1);
                    accumulate(0);
                });
                collapse();
            } else
                emit({0x45, 0x31, 0xc0});
            tail();
        }
        byte(0xc3);
        finish();
        report.details.push_back(symbol + "  joint rotation count, lanes=" + std::to_string(lanes) +
                                 (pair.distance ? ", shared rotations=" + std::to_string(pair.common.size()) +
                                                      " distance=" + std::to_string(pair.distance)
                                                : "") +
                                 " bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::CyclicCount& plan, Target target,
                 Report& report) {
    Counter(image, plan).write(symbol, target, report);
}
} // namespace hap::x64
