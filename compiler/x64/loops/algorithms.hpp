#pragma once
#include "x64/integer_code.hpp"
#include "x64/generate.hpp"

namespace hap::x64::loops {
class Algorithms : public IntegerCode {
  protected:
    static constexpr Reg ports = r15, results = r14;
    std::vector<size_t> rejected;
    void reject(uint8_t condition) {
        rejected.push_back(branch(condition));
    }
    explicit Algorithms(obj::Image& os) : IntegerCode(os) {}

    // Lowbit is zero or an exact power of two. Integer-to-single
    // conversion is exact for every such operand. The unbiased exponent
    // gives ctz per lane without an AVX-512 leading-zero instruction.
    void odd(unsigned x, unsigned k) {
        regop(0xfa, 1, k, 6, x);
        regop(0xdb, 1, k, k, x);
        regop(0x5b, 0, k, 0, k);
        regop(0x72, 1, 2, k, k);
        byte(23);
        regop(0xfa, 1, k, k, 7);
        instruction(2, 0x45, false, x, x, k);
    }
    void packed_divisors() {
        cmp(r8, 8);
        auto tail = branch(0x82);
        wide = true;
        regop(0xef, 1, 6, 6, 6);
        regop(0xef, 1, 8, 8, 8);
        constant(7, [](unsigned) { return 127u; });
        const auto batch = bytes.size();
        sub(r8, 8);
        Pack::load(0, {r10, r8, 2, 0, {}});
        Pack::load(1, {r11, r8, 2, 0, {}});
        regop(0xeb, 1, 2, 0, 1);
        regop(0x50, 0, ax, 0, 2);
        rr(0x85, ax, ax, false);
        reject(0x85);
        odd(0, 2);
        odd(1, 3);
        instruction(2, 0x3b, false, 9, 2, 3); // minimum common power of two
        // gcd(0,b)=b. Replicate the other odd factor into a zero
        // lane, including the case in which both inputs are zero.
        for (unsigned j = 0; j < 2; ++j) {
            regop(0x76, 1, 4, j, 6);
            regop(0xdb, 1, 4, 4, 1 - j);
            regop(0xeb, 1, j, j, 4);
        }
        // Both live factors are odd. Subtraction and removal of
        // trailing zeros preserve their gcd. Freeze equal lanes while
        // the others converge, then restore their shared power of two.
        const auto again = bytes.size();
        regop(0xfa, 1, 2, 0, 1);
        instruction(2, 0x3b, false, 0, 0, 1);
        instruction(2, 0x1e, false, 1, 0, 2);
        instruction(2, 0x17, false, 2, 0, 2); // vptest
        auto done = branch(0x84);
        regop(0x76, 1, 4, 1, 6);
        regop(0xdb, 1, 4, 4, 0);
        odd(1, 5);
        regop(0xeb, 1, 1, 1, 4);
        resolve(branch(0), again);
        here(done);
        instruction(2, 0x47, false, 0, 0, 9);
        // Fewer than 2^31 terms, each at most INT32_MAX. Four
        // unsigned 64-bit accumulators are enough for every sum.
        regop(0x62, 1, 1, 0, 6);
        regop(0x6a, 1, 2, 0, 6);
        regop(0xd4, 1, 1, 1, 2);
        regop(0xd4, 1, 8, 8, 1);
        cmp(r8, 8);
        resolve(branch(0x83), batch);
        instruction(3, 0x19, false, 8, 0, 1);
        byte(1);
        wide = false;
        regop(0xd4, 1, 8, 8, 1);
        regop(0x73, 1, 3, 1, 8);
        byte(8);
        regop(0xd4, 1, 8, 8, 1);
        instruction(1, 0x7e, true, 8, 0, r9);
        here(tail);
    }
    void divisors(int32_t x, int32_t y) {
        load(r8, ports, x + 8);
        operand(0x3b, r8, ports, y + 8, none, 0, true);
        reject(0x85);
        load(r10, ports, x);
        load(r11, ports, y);
        zero(r9);
        if (vex)
            packed_divisors();
        rr(0x85, r8, r8);
        auto done = branch(0x84);
        auto tail = bytes.size();
        sub(r8, 1);
        load32(ax, r10, 0, r8, 2);
        load32(cx, r11, 0, r8, 2);
        rr(0x85, ax, ax, false);
        reject(0x88);
        rr(0x85, cx, cx, false);
        reject(0x88);
        auto complete = branch(0x84);
        auto repeat = bytes.size();
        zero(dx);
        emit({0xf7, 0xf1}); // div ecx
        mov(ax, cx);
        mov(cx, dx);
        rr(0x85, cx, cx, false);
        resolve(branch(0x85), repeat);
        here(complete);
        rr(0x01, r9, ax);
        rr(0x85, r8, r8);
        resolve(branch(0x85), tail);
        here(done);
        mov(ax, r9);
    }
};
} // namespace hap::x64::loops
