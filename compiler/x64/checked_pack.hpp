#pragma once

#include "x64/int_pack.hpp"

#include <algorithm>

namespace hap::x64 {
// AVX-512F checked arithmetic. The accumulator for add/sub/neg holds
// sign bits, the one for products holds the biased high halves. Only
// one branch protects the entire group of 16 results.
class CheckedPack : public IntPack {
    static constexpr unsigned signs = 24, products = 25, next_signs = 26;
    static constexpr unsigned indices = 27, upper = 28, bias = 29, sign_bit = 30;
    void odd(unsigned dst, unsigned x) {
        instruction(1, 0x73, true, 2, dst, x); // vpsrlq dst,x,32
        byte(32);
    }
    void multiply16(unsigned r, unsigned a, unsigned b, bool accumulate) {
        // Widen even and odd lanes separately. VPERMI2D restores the
        // low halves to input order without narrowing the proof.
        instruction(2, 0x28, true, 4, a, b);
        odd(r, a);
        if (a != b)
            odd(5, b);
        instruction(2, 0x28, true, 5, r, a == b ? r : 5);
        copy(r, indices);
        instruction(2, 0x76, false, r, 4, 5);
        // p fits signed i32 iff unsigned(p + 2^31) < 2^32.
        instruction(1, 0xd4, true, 4, 4, bias);
        instruction(1, 0xd4, true, 5, 5, bias);
        if (accumulate)
            logic(products, 4, 5, 0xfe); // products | even | odd
        else
            regop(0xeb, 1, products, 4, 5);
    }

  protected:
    explicit CheckedPack(obj::Image& os) : IntPack(os) {}
    void int_op(unsigned opcode, unsigned dst, unsigned a, unsigned b) {
        if (!vex)
            copy(dst, a);
        regop(opcode, 1, dst, a, b);
    }
    void top_bit(unsigned dst, unsigned src, bool extend) {
        if (!vex)
            copy(dst, src);
        regop(0x72, 1, extend ? 4 : 2, dst, vex ? src : dst);
        byte(31);
    }
    void magnitude(unsigned dst, unsigned a) {
        if (vex)
            instruction(2, 0x1e, false, dst, 0, a);
        else {
            top_bit(4, a, true);
            int_op(0xef, dst, a, 4);
            int_op(0xfa, dst, dst, 4);
        }
        // Only abs(INT_MIN) leaves a sign bit set. Supply that bit to
        // the same ordered recovery path used for signed addition.
    }
    // All operations here are total, so a chain of masks and bounds
    // needs no branch or error accumulator in the packed loop.
    void total(ir::Op op, unsigned r, unsigned a, unsigned b) {
        using ir::Op;
        switch (op) {
        case Op::minimum:
        case Op::maximum:
            if (vex)
                instruction(2, op == Op::minimum ? 0x39 : 0x3d, false, r, a, b);
            else {
                int_op(0x66, 4, a, b); // a > b
                int_op(0xef, r, a, b);
                int_op(0xdb, r, r, 4);
                int_op(0xef, r, r, op == Op::minimum ? a : b);
            }
            break;
        case Op::sign:
            // (a >> 31) | (unsigned(-a) >> 31), including INT_MIN.
            int_op(0xef, r, r, r);
            int_op(0xfa, r, r, a);
            top_bit(r, r, false);
            top_bit(4, a, true);
            int_op(0xeb, r, r, 4);
            break;
        case Op::bit_and:
            int_op(0xdb, r, a, b);
            break;
        case Op::bit_or:
            int_op(0xeb, r, a, b);
            break;
        case Op::bit_xor:
            int_op(0xef, r, a, b);
            break;
        case Op::bit_not:
            if (evex)
                logic(r, a, a, 0x33); // complement the second operand
            else {
                int_op(0x76, 4, 4, 4);
                int_op(0xef, r, a, 4);
            }
            break;
        default:
            throw std::logic_error("invalid integer operation");
        }
    }
    void prepare16(const ir::Kernel& k) {
        using ir::Op;
        if (std::any_of(k.nodes.begin(), k.nodes.end(), [](auto& t) { return t.op == Op::mul; })) {
            constant(indices, [](unsigned i) { return (i & ~1u) + 16 * (i & 1); });
            constant(upper, [](unsigned i) { return i % 2 ? UINT32_MAX : 0u; });
            constant(bias, [](unsigned i) { return i % 2 ? 0u : 0x80000000u; });
        }
        if (std::any_of(k.nodes.begin(), k.nodes.end(),
                        [](auto& t) { return checks_overflow(t.op) && t.op != Op::mul; }))
            constant(sign_bit, [](unsigned) { return 0x80000000u; });
    }
    void checked16(const ir::Kernel& k, const std::vector<unsigned>& regs, std::vector<size_t>& recovery) {
        using ir::Op;
        bool sign = false, product = false;
        for (size_t i = 0; i < k.nodes.size(); ++i) {
            const auto& t = k.nodes[i];
            const unsigned r = regs[i];
            if (t.op == Op::literal) {
                constant(r, [&](unsigned) { return static_cast<uint32_t>(t.bits); });
                continue;
            }
            if (t.op <= Op::right) {
                if (k.uniform(t.op))
                    replicate(r, Memory{1});
                else
                    load(r, mem(t.op == Op::left ? 1 : 2));
                continue;
            }
            const auto a = regs[t.a], b = regs[t.b];
            if (t.op == Op::mul) {
                multiply16(r, a, b, product);
                product = true;
                continue;
            }
            if (!checks_overflow(t.op)) {
                total(t.op, r, a, b);
                continue;
            }
            const auto mask = sign ? next_signs : signs;
            if (t.op == Op::abs) {
                magnitude(r, a);
                copy(mask, r);
            } else if (t.op == Op::neg) {
                regop(0xef, 1, r, r, r);
                regop(0xfa, 1, r, r, a);
                regop(0xdb, 1, mask, a, r);
            } else {
                const bool add = t.op == Op::add;
                regop(add ? 0xfe : 0xfa, 1, r, a, b);
                if (add && a == b)
                    regop(0xef, 1, mask, r, a);
                else {
                    // Index the ternary truth table by (result,a,b).
                    // Addition overflows at 011 or 100. Subtraction
                    // overflows at 010 or 101.
                    copy(mask, r);
                    logic(mask, a, b, add ? 0x18 : 0x24);
                }
            }
            if (sign)
                regop(0xeb, 1, signs, signs, mask);
            sign = true;
        }
        if (sign)
            instruction(2, 0x27, false, 1, signs, sign_bit); // vptestmd k1
        if (product)
            instruction(2, 0x27, false, 2, products, upper);
        if (sign || product) {
            emit({0xc5, 0xf8, 0x98}); // kortestw
            byte(!sign ? 0xd2 : product ? 0xca : 0xc9);
            recovery.push_back(branch(0x85));
        }
        store(regs[k.result], mem(8));
    }
};
} // namespace hap::x64
