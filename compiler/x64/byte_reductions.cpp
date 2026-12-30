#include "x64/byte_compare.hpp"
#include "x64/compact_lanes.hpp"

namespace hap::x64 {
namespace {
class ByteSpanKernel final : public ByteCondition {
    // RCX points to the threshold. RDX is the cursor, R8 the input
    // length, R10 the last safe start. All pointers refer to one
    // borrowed span. Broadcast once and reuse across every vector.
    void population() {
        emit({0xf3, 0x0f, 0xb8, 0xc0, 0x41, 0x01, 0xc1}); // popcnt eax,eax and add r9d,eax
    }
    void count(unsigned width) {
        emit({0x45, 0x31, 0xc9});
        const auto top = bytes.size();
        mask(false);
        population();
        emit({0x48, 0x83, 0xc2});
        byte(width);
        emit({0x4c, 0x39, 0xd2}); // cmp rdx,r10
        resolve(branch(0x86), top);
        // From 1 to width bytes of the last legal load were included
        // above. Discard these low bits before adding the final count.
        emit({0x89, 0xd1, 0x44, 0x29, 0xd1, 0x83, 0xf9});
        byte(width);
        const auto done = branch(0x84);
        emit({0x4c, 0x89, 0xd2});
        mask(false);
        emit({0xd3, 0xe8}); // shr eax,cl
        population();
        here(done);
        emit({0x44, 0x89, 0xc8});
    }
    void search(unsigned width, bool negate) {
        emit({0x49, 0x89, 0xd1}); // mov r9,rdx
        const auto top = bytes.size();
        mask(false, negate);
        emit({0x85, 0xc0});
        const auto hit = branch(0x85);
        emit({0x48, 0x83, 0xc2});
        byte(width);
        emit({0x4c, 0x39, 0xd2});
        resolve(branch(0x86), top);
        // An overlapping prefix is already known to contain no match.
        emit({0x48, 0x83, 0xea});
        byte(width);
        emit({0x4c, 0x39, 0xd2});
        const auto miss = branch(0x84);
        emit({0x4c, 0x89, 0xd2});
        resolve(branch(0), top);
        here(hit);
        emit({0x0f, 0xbc, 0xc0, 0x44, 0x29, 0xca, 0x01, 0xd0}); // bsf + cursor - start
        const auto done = branch(0);
        here(miss);
        emit({0x44, 0x89, 0xc0}); // mov eax,r8d
        here(done);
    }
    // Expand eight selected ordinals at a time, in ascending order.
    // The mask table is also used by stable numeric filters. A full
    // output store is allowed only with room for all 32 input lanes.
    // Advancing by the number of matches overwrites the unused suffix.
    void expand() {
        const unsigned base = bits ? 2 : 4;
        const unsigned stride = bits ? 1 : 5;
        wide = false;
        regop(0x6e, 1, base, 0, 11); // vmovd xmmBase,r11d
        wide = true;
        prefix(1, 0, nullptr, 2, false, base, base);
        byte(0x58);
        byte(0xc0 | (base << 3) | base); // vpbroadcastd
        obj::Bytes increments;
        for (unsigned j = 0; j < 8; ++j)
            obj::put32(increments, 8);
        memop(0x6f, 2, stride, 0, Memory::constant(image.constant(increments, 32)));
        const Memory indices{10, 1, 3, 0, {}};
        for (unsigned i = 0; i < 4; ++i) {
            if (i) {
                emit({0xc1, 0xe8, 8});
                regop(0xfe, 1, base, base, stride);
            }
            emit({0x0f, 0xb6, 0xc8}); // movzx ecx,al
            prefix(1, 0, &indices, 2);
            byte(0x31);
            modrm(0, indices); // vpmovzxbd ymm0,[r10+rcx*8]
            regop(0xfe, 1, 0, 0, base);
            memop(0x7f, 2, 0, 0, Memory{8, -1, 0, 0, {}});
            emit({0xf3, 0x0f, 0xb8, 0xc9, 0x4d, 0x8d, 0x04, 0x88}); // popcnt ecx,ecx then lea r8,[r8+4*rcx]
        }
    }

    // RDX points at the current block, R11D is its first unprocessed
    // ordinal. R8 and R9 delimit writable scratch. The fifth argument
    // is the last safe start. This leaf leaves RSP unchanged.
    void enumerate() {
        constexpr unsigned width = ByteReduction::lanes;
        static_assert(width == 32);
        emit({0x4c, 0x8d, 0x15});
        ref(image.string(compact_lanes(false)));
        emit({0x45, 0x31, 0xdb});
        const auto top = bytes.size();
        mask(false);
        const auto drain = bytes.size();
        emit({0x85, 0xc0});
        const auto empty = branch(0x84);
        emit({0xf3, 0x0f, 0xb8, 0xc8, 0x83, 0xf9, 7}); // popcnt ecx,eax then cmp ecx,7
        const auto sparse = branch(0x82);
        emit({0x49, 0x8d, 0x88, 128, 0, 0, 0, 0x4c, 0x39, 0xc9}); // cmp out+128,limit
        const auto tight = branch(0x87);
        expand();
        const auto packed = branch(0);

        here(sparse);
        here(tight);
        const auto single = bytes.size();
        emit({0x4d, 0x39, 0xc8}); // cmp r8,r9
        const auto overflow = branch(0x83);
        emit({0x0f, 0xbc, 0xc8, 0x44, 0x01, 0xd9, 0x41, 0x89, 0x08}); // *out = ordinal + bsf(mask)
        emit({0x49, 0x83, 0xc0, 4, 0x8d, 0x48, 0xff, 0x21, 0xc8});    // out++, mask &= mask - 1
        resolve(branch(0x85), single);

        here(empty);
        here(packed);
        emit({0x48, 0x83, 0xc2, width, 0x41, 0x83, 0xc3, width});
        emit({0x48, 0x3b, 0x54, 0x24, 0x28}); // cmp rdx,[rsp+40]
        resolve(branch(0x86), top);
        emit({0x89, 0xd1, 0x2b, 0x4c, 0x24, 0x28, 0x83, 0xf9, width});
        const auto done = branch(0x84);
        // Keep R11D at the next ordinal. The shifted tail starts there.
        emit({0x48, 0x8b, 0x54, 0x24, 0x28});
        mask(false);
        emit({0xd3, 0xe8});
        resolve(branch(0), drain);
        here(done);
        emit({0x4c, 0x89, 0xc0}); // mov rax,r8
        const auto success = branch(0);
        here(overflow);
        emit({0x31, 0xc0}); // request ordinary evaluation
        here(success);
    }

  public:
    using ByteCondition::ByteCondition;
    void reduce(ByteReduction::Mode mode, Target target, Report& report) {
        using R = ByteReduction::Mode;
        start(k.symbol);
        wide = vex = target.avx && target.avx2;
        if (target.scalar || (bits && !vex) ||
            ((mode == R::count || mode == R::positions) && (!vex || !target.popcnt)))
            throw std::logic_error("unavailable byte reduction instructions");
        constexpr unsigned maximum_width = 32;
        static_assert(maximum_width <= ByteReduction::minimum);
        const unsigned width = wide ? maximum_width : 16;
        broadcast();
        if (mode == R::positions) {
            enumerate();
            report.popcnt = true;
        } else {
            emit({0x4e, 0x8d, 0x54, 0x02});
            byte(256 - width); // lea r10,[rdx+r8-width]
            if (mode == R::count) {
                count(width);
                report.popcnt = true;
            } else
                search(width, mode == R::first_false);
        }
        clear_high();
        byte(0xc3);
        finish();
        if (vex)
            report.avx = report.avx2 = true;
        report.details.push_back(k.symbol +
                                 (mode == R::positions     ? "  byte positions  "
                                  : mode == R::count       ? "  byte count  "
                                  : mode == R::first_false ? "  first false byte  "
                                                           : "  first true byte  ") +
                                 (vex ? "AVX2" : "SSE2"));
    }
};
} // namespace

void value_code::ByteClasses::emit_reductions(obj::Image& image, Target target, Report& report) const {
    for (const auto& [key, symbol] : reductions) {
        const auto& [source, mode] = key;
        ir::Kernel kernel;
        kernel.symbol = symbol;
        if (const auto* test = std::get_if<ir::Predicate>(&source))
            kernel.predicate = *test;
        ByteSpanKernel(image, kernel, std::get_if<ByteFilter>(&source)).reduce(mode, target, report);
    }
}
} // namespace hap::x64
