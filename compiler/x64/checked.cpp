#include "x64/generate.hpp"
#include "x64/checked_block.hpp"

namespace hap::x64 {
namespace {
// RCX is free, RDX = input, R8 = output, R9 = remaining. RAX keeps
// the next input position and R10D holds the last committed accumulator.
// The scalar continuation is entered before any speculative result escapes.
class CheckedFold final : public CheckedBlock {
    bool scan;
    unsigned lanes;
    static constexpr unsigned block = 64;
    std::vector<std::pair<size_t, unsigned>> failures;

    void combine(unsigned op, unsigned dst, unsigned src) {
        regop(op, 1, dst, dst, src);
    }

    void prefixes() {
        // Compute independent eight-element local prefixes. Select the
        // final lane before adding the running carry, so the dependency
        // between consecutive packs is just the carry addition itself.
        for (unsigned i = 0; i < block; i += 8) {
            load(0, mem(2, i * 4));
            for (unsigned step : {4u, 8u}) {
                regop(0x73, 1, 7, 1, 0);
                byte(step); // vpslldq
                combine(0xfe, 0, 1);
            }
            prefix(1, 0, nullptr, 3);
            emit({0x46, 0xc8, 8}); // vperm2i128 zero low half, copy low to high
            regop(0x70, 1, 1, 0, 1);
            byte(255); // vpshufd broadcast lower half total
            combine(0xfe, 0, 1);
            prefix(1, 5, nullptr, 2);
            emit({0x36, 0xd0}); // vpermd ymm2,ymm5,ymm0
            combine(0xfe, 0, 3);
            combine(0xfe, 3, 2);
            store(0, mem(8, i * 4));
        }
        wide = false;
        prefix(1, 0);
        emit({0x7e, 0xd9, 0x41, 0x89, 0xca}); // vmovd ecx,xmm3, mov r10d,ecx
    }

    void packed() {
        // If -2^30 <= accumulator < 2^30 and each term is in
        // [-2^24,2^24), all 64 prefixes fit a signed 32-bit lane.
        // Test the whole block and compute a speculative modular sum.
        // Larger values are legal. They only require the ordered path.
        obj::Bytes constants;
        for (unsigned i = 0; i < lanes; ++i)
            obj::put32(constants, vex ? 0xff000000 : 0x01000000);
        const auto limit = Memory::constant(image.constant(constants, lanes * 4));
        compare(block);
        const auto few = branch(0x82);
        if (!vex)
            load(4, limit);
        if (scan) {
            obj::Bytes last;
            for (unsigned i = 0; i < 8; ++i)
                obj::put32(last, 7);
            load(5, Memory::constant(image.constant(last, 32)));
            combine(0xef, 3, 3);
        }
        const auto start = bytes.size();
        emit({0x41, 0x8d, 0x8a});
        word(0x40000000); // ecx = r10d + 2^30
        emit({0x85, 0xc9});
        auto large_carry = branch(0x88);
        if (!scan)
            combine(0xef, 0, 0);
        combine(0xef, 1, 1);
        for (unsigned i = 0; i < block; i += lanes) {
            load(2, mem(2, i * 4));
            if (!scan)
                combine(0xfe, 0, 2); // paddd
            if (vex) {
                prefix(1, 0, nullptr, 2);
                emit({0x1e, 0xd2}); // vpabsd ymm2,ymm2. INT_MIN still has bit 31.
            } else
                combine(0xfe, 2, 4); // bias by 2^24, test top 7 bits
            combine(0xeb, 1, 2);     // por
        }
        size_t large_term;
        if (vex) {
            prefix(1, 0, &limit, 2);
            byte(0x17);
            modrm(1, limit); // vptest
            large_term = branch(0x85);
            if (scan)
                prefixes();
            else {
                prefix(1, 0, nullptr, 3);
                emit({0x19, 0xc1, 1}); // high 128 bits to xmm1
                wide = false;
                combine(0xfe, 0, 1);
            }
        } else {
            regop(0x72, 1, 2, 1, 1);
            byte(25); // psrld
            combine(0xef, 2, 2);
            combine(0x76, 1, 2); // pcmpeqd
            emit({0x0f, 0x50, 0xc9, 0x83, 0xf9, 15});
            large_term = branch(0x85);
        }
        if (!scan) {
            for (unsigned distance : {8u, 4u}) {
                if (!vex)
                    copy(1, 0);
                regop(0x73, 1, 3, 1, vex ? 0 : 1);
                byte(distance);
                combine(0xfe, 0, 1);
            }
            prefix(1, 0);
            emit({0x7e, 0xc1, 0x41, 0x01, 0xca}); // movd ecx,xmm0, add r10d,ecx
        }
        add_index(block);
        decrement(block);
        compare(block);
        resolve(branch(0x83), start);
        here(large_term);
        here(large_carry);
        clear_high();
        here(few);
    }
    void ordered(unsigned count) {
        compare(count);
        auto skip = branch(0x82);
        auto head = bytes.size();
        for (unsigned i = 0; i < count; ++i) {
            emit({0x44, 0x03});
            modrm(2, mem(2, i * 4)); // add r10d,[rdx+rax*4+i*4]
            failures.emplace_back(branch(0x80), i);
            if (scan) {
                emit({0x45, 0x89});
                modrm(2, mem(8, i * 4));
            }
        }
        add_index(count);
        decrement(count);
        if (count > 1)
            compare(count);
        resolve(branch(count == 1 ? 0x85 : 0x83), head);
        here(skip);
    }

  public:
    CheckedFold(obj::Image& os, bool prefix_sum, Target target)
        : CheckedBlock(os), scan(prefix_sum), lanes(target.scalar ? 1u
                                                    : target.avx2 ? 8u
                                                    : scan        ? 1u
                                                                  : 4u) {
        if (lanes == 8 && target.avx512f && target.avx512vl)
            lanes = 16;
        wide = vex = lanes >= 8;
        evex = lanes == 16;
    }
    void write(const ir::Kernel& k, Report& report) {
        const auto begin = start(k.symbol, k.visible);
        emit({0x31, 0xc0, 0x45, 0x31, 0xd2}); // i = 0, sum = 0
        if (vex)
            report.avx = report.avx2 = true;
        if (evex) {
            report.avx512f = report.avx512vl = true;
            blocks16(scan);
        } else if (lanes > 1)
            packed();
        ordered(4);
        ordered(1);
        if (!scan)
            emit({0x45, 0x89, 0x10}); // output[0] = sum
        emit({0x31, 0xc0, 0xc3});
        for (auto [jump, offset] : failures) {
            here(jump);
            if (offset)
                add_index(offset);
            emit({0x48, 0xc1, 0xe0, 0x10, 0x48, 0x83, 0xc8, 1, 0xc3});
        }
        finish();
        report.details.push_back(
            k.symbol + "  i32 checked " + (scan ? "scan" : "sum") +
            (lanes == 16 ? (scan ? " exact prefixes=64" : " range-checked blocks=256,64 exact prefixes=64")
             : lanes > 1 ? " range-checked blocks=64"
                         : "") +
            " lanes=" + std::to_string(lanes) + " unroll=4 bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_checked_fold(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    CheckedFold(image, k.algorithm == ir::Algorithm::checked_scan, target).write(k, report);
}
} // namespace hap::x64
