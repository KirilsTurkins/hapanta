#include "x64/float.hpp"

namespace hap::x64 {
void FloatMap::run_extreme(Report& report) {
    const bool maximum = k.algorithm == ir::Algorithm::maximum;
    const auto infinity = splat(fp64 ? 0x7ff0000000000000ull : 0x7f800000u);
    const auto sign = maximum ? splat(uint64_t{1} << (size() * 8 - 1)) : Memory{};
    const auto saved = Memory::stack(plan.spills * 32);
    emit({0x4d, 0x85, 0xc9}); // test r9,r9
    const auto empty = branch(0x84);

    // Hardware MIN selects its second operand on ties and unordered
    // inputs. Combine both directions. Equal numbers have equal bits
    // except for zero, where OR retains the negative sign. If either
    // input is NaN, one comparison forwards it. OR retains the all-ones
    // exponent and a nonzero fraction. Maximum is -minimum(-x).
    // Squaring and absolute value produce only positive-sign numbers
    // (including +0) or NaNs. Their unsigned bit order is numeric order
    // with every NaN above infinity. A single packed integer maximum
    // therefore suffices, even when a NaN has its sign bit set.
    bool bits = unsigned_peak;
    auto merge = [&](unsigned acc, unsigned src) {
        if (bits) {
            prefix(1, acc, nullptr, 2, fp64, acc, src);
            byte(0x3f);
            byte(0xc0 | ((acc & 7) << 3) | (src & 7)); // vpmaxud / vpmaxuq
            return;
        }
        const unsigned temp = src == 0 ? 1 : 0;
        if (!vex)
            copy(temp, src);
        regop(0x5d, pp(), temp, src, acc);
        regop(0x5d, pp(), acc, acc, src);
        if (evex)
            regop(0xeb, 1, acc, acc, temp); // vpord / vporq
        else
            regop(0x56, 0, acc, acc, temp);
    };
    auto update = [&](unsigned acc, unsigned delta) {
        if (plan.spills && !evex)
            store(acc, saved);
        const auto src = compute(delta);
        if (plan.spills && !evex)
            load(acc, saved);
        if (maximum && !bits)
            memop(0x57, 0, src, src, sign);
        merge(acc, src);
    };
    auto loop = [&](unsigned lanes, unsigned blocks) {
        const auto step = lanes * blocks;
        compare(step);
        const auto skip = branch(0x82);
        const auto head = bytes.size();
        for (unsigned i = 0; i < blocks; ++i)
            update(5 - i, i * lanes * size());
        add_index(step);
        decrement(step);
        if (step > 1)
            compare(step);
        resolve(branch(step == 1 ? 0x85 : 0x83), head);
        here(skip);
    };
    size_t complete = 0;
    if (plan.lanes > 1) {
        compare(plan.lanes);
        const auto small = branch(0x82);
        wide = vex;
        evex = plan.lanes * size() == 64;
        if (vex)
            report.avx = true;
        if (evex) {
            report.avx512f = true;
            if (plan.spills)
                report.avx512vl = true;
        }
        if (bits) {
            if (!evex)
                report.avx2 = true;
            regop(0x57, 0, 5, 5, 5);
        } else
            load(5, infinity);
        if (plan.unroll > 1) {
            for (unsigned i = 1; i < plan.unroll; ++i)
                copy(5 - i, 5);
            loop(plan.lanes, plan.unroll);
            if (plan.unroll == 4)
                merge(3, 2);
            merge(5, 4);
            if (plan.unroll == 4)
                merge(5, 3);
        }
        loop(plan.lanes, 1);
        // Min and max are idempotent on language values. The last full
        // pack may overlap earlier work, but never crosses an input end.
        emit({0x4d, 0x85, 0xc9});
        const auto aligned = branch(0x84);
        emit({0x4c, 0x01, 0xc8, 0x48, 0x83, 0xe8});
        byte(plan.lanes);
        update(5, 0);
        here(aligned);
        if (bits) {
            // Finish horizontally in the ordinary negated domain. This
            // also works when only the 512-bit variant has VPMAXUQ.
            memop(0x57, 0, 5, 5, sign);
            bits = false;
        }
        if (evex) {
            prefix(1, 0, nullptr, 3, true);
            emit({0x1b, 0xe9, 0x01}); // vextractf64x4 ymm1,zmm5,1
            evex = false;
            merge(5, 1);
        }
        if (wide) {
            prefix(1, 0, nullptr, 3);
            emit({0x19, 0xe9, 0x01}); // vextractf128 xmm1,ymm5,1
            wide = false;
            merge(5, 1);
        }
        auto horizontal = [&](unsigned mask) {
            if (!vex)
                copy(1, 5);
            regop(0xc6, 0, 1, 5, 5);
            byte(mask);
            merge(5, 1);
        };
        horizontal(0x4e); // exchange 64-bit halves
        if (!fp64)
            horizontal(0xb1); // exchange adjacent 32-bit lanes
        complete = branch(0);
        here(small);
    }
    scalar = true;
    load(5, infinity);
    loop(1, 1);
    if (complete)
        here(complete);
    if (maximum)
        memop(0x57, 0, 5, 5, sign);
    store(5, Memory{8, -1, 0, 0, {}});
    emit({0x31, 0xc0});
    const auto done = branch(0);
    here(empty);
    byte(0xb8);
    word(1);
    here(done);
    clear_high();
}
} // namespace hap::x64
