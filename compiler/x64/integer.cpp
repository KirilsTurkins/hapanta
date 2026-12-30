#include "x64/generate.hpp"
#include "x64/checked_pack.hpp"

#include <algorithm>

namespace hap::x64 {
namespace {
using ir::Op;
// The scalar path is also the precise recovery path. A packed operation
// with any overflowing lane branches back to this pack's first scalar,
// before that pack has been stored. It therefore preserves cell-first order.
class IntMap : public CheckedPack {
    const ir::Kernel& k;
    std::vector<unsigned> registers;
    std::vector<int> spills;
    std::vector<std::pair<size_t, unsigned>> failures;
    unsigned frame = 0;
    unsigned lanes = 1;

    bool vector_plan(bool avx2, bool high) {
        std::vector<size_t> last(k.nodes.size());
        for (size_t i = 0; i < k.nodes.size(); ++i) {
            const auto& t = k.nodes[i];
            if (t.op <= Op::literal)
                continue;
            if (!integer_operation(t.op) || (t.op == Op::mul && !avx2))
                return false;
            last[t.a] = i;
            if (arity(t.op) == 2)
                last[t.b] = i;
        }
        last[k.result] = k.nodes.size();
        size_t live[12]{};
        const auto limit = high ? 12u : 4u;
        for (size_t i = 0; i < k.nodes.size(); ++i) {
            unsigned reg = 0;
            while (reg < limit && live[reg] > i)
                ++reg;
            if (reg == limit)
                return false;
            registers.push_back(reg < 4 ? reg : reg + 12);
            live[reg] = last[i] + 1;
        }
        return true;
    }
    void plan_spills() {
        // Intermediate with one use as the next first source stays in r10d.
        std::vector<unsigned> uses(k.nodes.size());
        ++uses[k.result];
        for (const auto& t : k.nodes) {
            if (t.op <= Op::literal)
                continue;
            ++uses[t.a];
            if (arity(t.op) == 2)
                ++uses[t.b];
        }
        spills.resize(k.nodes.size(), -1);
        for (size_t i = 0; i < k.nodes.size(); ++i) {
            if (k.nodes[i].op <= Op::literal || !uses[i])
                continue;
            if (uses[i] == 1 &&
                ((i + 1 == k.nodes.size() && k.result == i) ||
                 (i + 1 < k.nodes.size() && k.nodes[i + 1].op > Op::literal && k.nodes[i + 1].a == i)))
                continue;
            if (frame > INT32_MAX - 16u)
                throw std::runtime_error("checked map frame exceeds x64 displacements");
            spills[i] = static_cast<int>(frame);
            frame += 4;
        }
        if (frame)
            frame = ((frame + 7) & ~15u) + 8;
    }
    void read32(unsigned id, bool second) {
        const auto& t = k.nodes[id];
        const unsigned r = second ? 3 : 2;
        if (t.op == Op::literal) {
            byte(0x41);
            byte(0xb8 | r);
            word(static_cast<uint32_t>(t.bits));
        } else if (t.op == Op::left || t.op == Op::right) {
            emit({0x44, 0x8b});
            modrm(r, k.uniform(t.op) ? Memory{1} : mem(t.op == Op::left ? 1 : 2));
        } else if (spills[id] >= 0) {
            emit({0x44, 0x8b});
            modrm(r, Memory::stack(static_cast<unsigned>(spills[id])));
        } else if (second)
            throw std::logic_error("missing checked operand location");
    }
    void scalar_body() {
        for (unsigned i = 0; i < k.nodes.size(); ++i) {
            const auto& t = k.nodes[i];
            if (t.op <= Op::literal)
                continue;
            read32(t.a, false);
            if (t.op == Op::abs) {
                emit({0x45, 0x89, 0xd3, 0x41, 0xf7, 0xda, 0x45, 0x0f, 0x48,
                      0xd3}); // neg then cmovs, OF preserved
            } else if (t.op == Op::sign) {
                emit({0x45, 0x89, 0xd3, 0x41, 0xc1, 0xfa, 31, 0x41, 0xf7, 0xdb, 0x41, 0xc1, 0xeb, 31, 0x45,
                      0x09, 0xda});
            } else if (t.op == Op::minimum || t.op == Op::maximum) {
                read32(t.b, true);
                emit({0x45, 0x39, 0xda, 0x45, 0x0f, static_cast<uint8_t>(t.op == Op::minimum ? 0x4f : 0x4c),
                      0xd3});
            } else if (t.op == Op::bit_not)
                emit({0x41, 0xf7, 0xd2});
            else if (t.op >= Op::bit_and && t.op <= Op::bit_xor) {
                read32(t.b, true);
                emit({0x45,
                      static_cast<uint8_t>(t.op == Op::bit_and  ? 0x21
                                           : t.op == Op::bit_or ? 0x09
                                                                : 0x31),
                      0xda});
            } else if (t.op == Op::neg)
                emit({0x41, 0xf7, 0xda});
            else if (t.op == Op::add && t.a == t.b)
                emit({0x45, 0x01, 0xd2});
            else if (k.nodes[t.b].op == Op::literal) {
                if (t.op == Op::mul)
                    emit({0x45, 0x69, 0xd2});
                else
                    emit({0x41, 0x81, static_cast<uint8_t>(t.op == Op::add ? 0xc2 : 0xea)});
                word(static_cast<uint32_t>(k.nodes[t.b].bits));
            } else {
                read32(t.b, true);
                if (t.op == Op::mul)
                    emit({0x45, 0x0f, 0xaf, 0xd3});
                else
                    emit({0x45, static_cast<uint8_t>(t.op == Op::add ? 0x01 : 0x29), 0xda});
            }
            if (checks_overflow(t.op))
                failures.emplace_back(branch(0x80), i + 1); // jo
            if (spills[i] >= 0) {
                emit({0x44, 0x89});
                modrm(2, Memory::stack(static_cast<unsigned>(spills[i])));
            }
        }
        read32(k.result, false);
        emit({0x45, 0x89});
        modrm(2, mem(8));
    }
    // A short scalar prefix aligns every stream at once when all base
    // pointers share an offset. Mixed offsets keep the unaligned loop.
    // No overlapping stores or rereads, even for an in-place map.
    void align_output() {
        compare(512);
        auto short_array = branch(0x82);
        emit({0x41, 0xf6, 0xc0, 0x3c}); // test r8b, 60
        auto aligned = branch(0x84);
        emit({0x45, 0x89, 0xc2, 0x41, 0x31, 0xd2}); // r10d = r8d xor edx
        if (!k.monad && !k.broadcast)
            emit({0x45, 0x89, 0xc3, 0x41, 0x31, 0xcb, 0x45, 0x09, 0xda});
        emit({0x41, 0xf6, 0xc2, 0x3c});
        const auto mixed = branch(0x85);
        const auto start = bytes.size();
        evex = false;
        scalar_body();
        evex = true;
        add_index(1);
        decrement(1);
        emit({0x4d, 0x8d, 0x14, 0x80, 0x41, 0xf6, 0xc2, 0x3c}); // test (r8 + rax*4) & 60
        resolve(branch(0x85), start);
        here(mixed);
        here(aligned);
        here(short_array);
    }
    void multiply(unsigned r, unsigned a, unsigned b) {
        // VPMULDQ widens alternate signed lanes. Pair the two products
        // back into separate low and high vectors, then test whether the
        // discarded halves are exactly the sign extensions of the lows.
        auto extend = [&](unsigned dst, unsigned x, unsigned y) {
            prefix(1, x, nullptr, 2);
            emit({0x28, static_cast<uint8_t>(0xc0 | (dst << 3) | y)});
        };
        auto blend = [&](unsigned dst, unsigned even, unsigned odd) {
            prefix(1, even, nullptr, 3);
            emit({0x02, static_cast<uint8_t>(0xc0 | (dst << 3) | odd), 0xaa});
        };
        auto shift_odd = [&](unsigned dst, unsigned src) {
            regop(0x73, 1, 2, dst, src);
            byte(32);
        };
        extend(4, a, b);
        shift_odd(r, a);
        if (a != b)
            shift_odd(5, b);
        extend(5, r, a == b ? r : 5);
        regop(0x73, 1, 6, r, 5);
        byte(32);
        blend(r, 4, r);
        shift_odd(4, 4);
        blend(4, 4, 5);
        regop(0x72, 1, 4, 5, r);
        byte(31);
        int_op(0xef, 4, 4, 5);
        prefix(1, 0, nullptr, 2);
        emit({0x17, 0xe4}); // vptest ymm4,ymm4
    }
    void packed_body(std::vector<size_t>& recovery) {
        for (size_t i = 0; i < k.nodes.size(); ++i) {
            const auto& t = k.nodes[i];
            const unsigned r = registers[i];
            if (t.op == Op::literal) {
                obj::Bytes values;
                for (unsigned j = 0; j < lanes; ++j)
                    obj::put32(values, static_cast<uint32_t>(t.bits));
                load(r, Memory::constant(image.constant(values, lanes * 4)));
                continue;
            }
            if (t.op <= Op::right) {
                if (k.uniform(t.op))
                    replicate(r, Memory{1});
                else
                    load(r, mem(t.op == Op::left ? 1 : 2));
                continue;
            }
            const auto a = registers[t.a], b = registers[t.b];
            if (t.op == Op::mul) {
                multiply(r, a, b);
                recovery.push_back(branch(0x85));
                continue;
            }
            if (!checks_overflow(t.op)) {
                total(t.op, r, a, b);
                continue;
            }
            if (t.op == Op::abs) {
                magnitude(r, a);
                copy(4, r);
            } else if (t.op == Op::neg) {
                int_op(0xef, r, r, r);
                int_op(0xfa, r, r, a);
                int_op(0xdb, 4, a, r); // x and -x both negative only at INT_MIN
            } else {
                const bool add = t.op == Op::add;
                int_op(add ? 0xfe : 0xfa, r, a, b);
                int_op(0xef, 4, a, r);
                if (!(add && a == b)) {
                    // add: (a xor r) and (b xor r)
                    // sub: (a xor r) and (a xor b)
                    int_op(0xef, 5, b, add ? r : a);
                    int_op(0xdb, 4, 4, 5);
                }
            }
            if (vex)
                emit({0xc5, 0x7c, 0x50, 0xd4}); // vmovmskps r10d, ymm4
            else
                emit({0x44, 0x0f, 0x50, 0xd4});
            emit({0x45, 0x85, 0xd2});
            recovery.push_back(branch(0x85));
        }
        store(registers[k.result], mem(8));
    }

  public:
    IntMap(obj::Image& os, const ir::Kernel& kernel, Target target) : CheckedPack(os), k(kernel) {
        plan_spills();
        const bool high = target.avx512f && target.avx512vl;
        if (!target.scalar && vector_plan(target.avx2 || high, high))
            lanes = high ? 16 : target.avx2 ? 8 : 4;
        wide = vex = lanes >= 8;
        evex = lanes == 16;
    }
    void write(Report& report) {
        const auto start_at = start(k.symbol, k.visible);
        if (frame)
            adjust(frame, true);
        const auto prolog = static_cast<uint8_t>(bytes.size() - start_at);
        emit({0x31, 0xc0});
        if (evex)
            report.avx = report.avx512f = report.avx512vl = true;
        else if (vex)
            report.avx = report.avx2 = true;
        if (evex && k.nodes.size() <= 8)
            align_output();
        const auto peeled = failures.size();
        if (lanes > 1) {
            compare(lanes);
            auto few = branch(0x82);
            if (evex)
                prepare16(k);
            const auto head = bytes.size();
            std::vector<size_t> recovery;
            if (evex)
                checked16(k, registers, recovery);
            else
                packed_body(recovery);
            add_index(lanes);
            decrement(lanes);
            compare(lanes);
            resolve(branch(0x83), head);
            for (auto pos : recovery)
                here(pos);
            clear_high();
            here(few);
            evex = false;
        }
        emit({0x4d, 0x85, 0xc9});
        const auto empty = branch(0x84);
        const auto tail = bytes.size();
        scalar_body();
        add_index(1);
        decrement(1);
        resolve(branch(0x85), tail);
        here(empty);
        emit({0x31, 0xc0});
        std::vector<size_t> exits;
        if (!failures.empty())
            exits.push_back(branch(0));
        for (auto [jump, code] : failures) {
            here(jump);
            emit({0x48, 0xc1, 0xe0, 0x10, 0x48, 0x0d});
            word(code);
            exits.push_back(branch(0));
        }
        for (auto pos : exits)
            here(pos);
        if (frame)
            adjust(frame, false);
        byte(0xc3);
        finish();
        if (frame)
            image.frame(k.symbol, bytes.size() - start_at, prolog, frame);
        report.details.push_back(k.symbol + "  i32 checked map  lanes=" + std::to_string(lanes) +
                                 (k.broadcast ? " scalar broadcast" : "") +
                                 " checks=" + std::to_string(failures.size() - peeled) +
                                 " bytes=" + std::to_string(bytes.size() - start_at));
    }
};
} // namespace
void emit_integer(obj::Image& out, const ir::Kernel& kernel, Target target, Report& report) {
    IntMap(out, kernel, target).write(report);
}
} // namespace hap::x64
