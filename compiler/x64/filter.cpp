#include "x64/generate.hpp"
#include "x64/pack.hpp"
#include "x64/compact_lanes.hpp"

namespace hap::x64 {
namespace {
// Win64 arguments: RCX points at one threshold, RDX advances through
// the input, R8 is the output base and R9 is remaining length. RAX is
// the prefix length. At every store RAX <= number of consumed inputs.
class Filter final : public Pack {
    const ir::Kernel& kernel;
    const bool integral;
    const bool count_only;
    const bool matches;
    const unsigned condition;
    const unsigned other;
    const ir::Combine combine;
    bool pair() const {
        return combine != ir::Combine::single;
    }
    unsigned logic(unsigned both, unsigned either, unsigned different) const {
        return combine == ir::Combine::both ? both : combine == ir::Combine::either ? either : different;
    }
    static constexpr unsigned fp_cmp[]{0, 4, 0x11, 0x12, 0x1e, 0x1d};
    static constexpr unsigned int_cmp[]{0, 4, 1, 2, 6, 5};
    static constexpr unsigned scalar_cmp[]{0, 4, 1, 2, 1, 2};
    static constexpr unsigned integer_cc[]{0x94, 0x95, 0x9c, 0x9e, 0x9f, 0x9d};
    Memory input() const {
        return {2, -1, 0, 0, {}};
    }

    void previous(unsigned n) {
        if (matches) {
            emit({0x48, 0x83, 0xea});
            byte(n * size());
        }
    }
    void step(unsigned n) {
        if (matches) {
            // Private callers pass at most 64 items. Walk backwards so
            // the lowest set bit always names the first selected item,
            // even if the first pack is a scalar remainder.
            emit({0x48, 0xc1, 0xe0});
            byte(n);                  // shl rax,n
            emit({0x48, 0x09, 0xc8}); // or rax,rcx
            decrement(n);
            return;
        }
        emit({0x48, 0x01, 0xc8}); // add rax,rcx
        emit({0x48, 0x83, 0xc2});
        byte(n * size()); // add rdx,bytes
        decrement(n);
    }
    void one() {
        // Unconditional writes are contained in the n-element scratch
        // buffer. Only accepted values advance the output pointer.
        if (integral) {
            emit({0x8b, 0x0a}); // ecx = *rdx
            if (!count_only)
                emit({0x41, 0x89, 0x0c, 0x80});
            emit({0x44, 0x39, 0xd9, 0x0f});
            byte(integer_cc[condition]);
            byte(0xc1);
            if (pair()) {
                emit({0x44, 0x39, 0x12, 0x0f});
                byte(integer_cc[other]);
                byte(0xc5); // second test in ch
                byte(logic(0x20, 0x08, 0x30));
                byte(0xe9); // merge cl and ch
            }
            emit({0x0f, 0xb6, 0xc9});
        } else {
            load(0, input());
            if (!count_only)
                store(0, mem(8));
            // Reversing the inputs implements ordered > and >= even
            // on a processor with only the original SSE predicates.
            auto test = [&](unsigned dst, unsigned bound, unsigned which) {
                const auto a = which >= 4 ? bound : 0u;
                if (!vex)
                    copy(dst, a);
                regop(0xc2, pp(), dst, a, bound - a);
                byte(scalar_cmp[which]);
            };
            test(2, 1, condition);
            if (pair()) {
                test(3, 4, other);
                regop(logic(0x54, 0x56, 0x57), 0, 2, 2, 3);
            }
            prefix(1, 0);
            emit({0x7e, 0xd1, 0x83, 0xe1, 0x01}); // movd ecx,xmm2, and ecx,1
        }
        step(1);
    }
    void compress() {
        load(0, input());
        auto test = [&](unsigned mask, unsigned bound, unsigned which) {
            if (integral) {
                prefix(1, 0, nullptr, 3, false, mask, bound);
                byte(0x1f);
                byte(0xc0 | (mask << 3) | bound);
                byte(int_cmp[which]);
            } else {
                regop(0xc2, pp(), mask, 0, bound);
                byte(fp_cmp[which]);
            }
        };
        test(1, 1, condition);
        if (pair()) {
            test(2, 4, other);
            emit({0xc5, 0xf4});
            byte(logic(0x41, 0x45, 0x47));
            byte(0xca); // k1 = k1 op k2
        }
        if (!count_only) {
            const auto dest = mem(8);
            prefix(1, 0, &dest, 2, fp64, 0, 0, 1);
            byte(0x8a);
            modrm(0, dest); // vcompressps/pd [out]{k1},zmm0
        }
        emit({0xc5, 0xf8, 0x93, 0xc9}); // kmovw ecx,k1
    }
    void lut() {
        emit({0x4c, 0x8d, 0x15});
        ref(image.string(compact_lanes(fp64)));
    }
    void permute() {
        load(0, input());
        auto test = [&](unsigned dst, unsigned bound, unsigned which) {
            if (integral) {
                const auto a = which == 2 || which == 5 ? bound : 0u;
                regop(which < 2 ? 0x76 : 0x66, 1, dst, a, bound - a);
                if (pair() && (which == 1 || which == 3 || which == 5))
                    regop(0xef, 1, dst, dst, 5); // invert before combining
            } else {
                regop(0xc2, pp(), dst, 0, bound);
                byte(fp_cmp[which]);
            }
        };
        test(2, 1, condition);
        if (pair()) {
            test(3, 4, other);
            regop(logic(0xdb, 0xeb, 0xef), 1, 2, 2, 3);
        }
        regop(0x50, pp(), 1, 0, 2); // vmovmskps/pd ecx,ymm2
        if (integral && !pair() && (condition == 1 || condition == 3 || condition == 5))
            emit({0xf6, 0xd1}); // not cl
        if (count_only)
            return;
        const Memory indices{10, 1, 3, 0, {}};
        prefix(1, 0, &indices, 2);
        byte(0x31);
        modrm(3, indices); // vpmovzxbd ymm3,[r10+rcx*8]
        prefix(1, 3, nullptr, 2);
        emit({0x36, 0xd8}); // vpermd ymm3,ymm3,ymm0
        store(3, mem(8));
    }

  public:
    Filter(obj::Image& os, const ir::Kernel& k, Target target)
        : Pack(os), kernel(k), integral(k.type == ir::Element::i32),
          count_only(k.algorithm != ir::Algorithm::filter), matches(k.algorithm == ir::Algorithm::matches),
          condition(static_cast<unsigned>(k.predicate)), other(static_cast<unsigned>(k.second)),
          combine(k.combine) {
        fp64 = k.type == ir::Element::f64;
        vex = target.avx && !target.scalar && (matches || target.popcnt) && (target.avx2 || target.avx512f);
        evex = vex && target.avx512f;
        wide = vex;
    }
    void write(Report& report) {
        const auto start_at = start(kernel.symbol, kernel.visible);
        const auto lanes = vex ? (evex ? 64u : 32u) / size() : 1u;
        emit({0x31, 0xc0, 0x4d, 0x85, 0xc9});
        const auto empty = branch(0x84);
        if (matches) {
            emit({0x4a, 0x8d, 0x14});
            byte(fp64 ? 0xca : 0x8a); // lea rdx,[rdx+r9*size]
        }
        const Memory threshold{1, -1, 0, 0, {}};
        const Memory second{1, -1, 0, size(), {}};
        if (integral && pair() && !vex)
            emit({0x44, 0x8b, 0x51, 0x04}); // mov r10d,[rcx+4]
        if (integral)
            emit({0x44, 0x8b, 0x19}); // mov r11d,[rcx]
        if (vex) {
            report.avx = true;
            if (!matches)
                report.popcnt = true;
            if (evex)
                report.avx512f = true;
            else {
                report.avx2 = true;
                if (!count_only)
                    lut();
            }
            prefix(1, 0, &threshold, 2, false, 1);
            byte(fp64 ? 0x19 : 0x18);
            modrm(1, threshold);
            if (pair()) {
                replicate(4, second);
                if (integral && !evex)
                    regop(0x76, 1, 5, 5, 5); // all bits set
            }
            compare(lanes);
            const auto short_input = branch(0x82);
            const auto top = bytes.size();
            previous(lanes);
            if (evex)
                compress();
            else
                permute();
            if (!matches)
                emit({0xf3, 0x0f, 0xb8, 0xc9}); // popcnt ecx,ecx
            step(lanes);
            compare(lanes);
            resolve(branch(0x83), top);
            here(short_input);
        }
        evex = wide = false;
        scalar = true;
        if (vex && integral && pair())
            emit({0xc4, 0xc1, 0x79, 0x7e, 0xe2}); // vmovd r10d,xmm4 after LUT
        if (!vex && !integral) {
            load(1, threshold);
            if (pair())
                load(4, second);
        }
        emit({0x4d, 0x85, 0xc9});
        const auto done = branch(0x84);
        const auto tail = bytes.size();
        previous(1);
        one();
        resolve(branch(0x85), tail);
        here(done);
        clear_high();
        here(empty);
        byte(0xc3);
        finish();
        report.details.push_back(kernel.symbol +
                                 (matches      ? "  selection bits  lanes="
                                  : count_only ? "  filter count  lanes="
                                               : "  stable filter  lanes=") +
                                 std::to_string(lanes) + (pair() ? " two thresholds" : "") +
                                 (lanes == 1             ? " scalar"
                                  : matches              ? " mask"
                                  : count_only           ? " popcnt"
                                  : lanes * size() == 64 ? " compress"
                                                         : " permute") +
                                 " bytes=" + std::to_string(bytes.size() - start_at));
    }
};
} // namespace
void emit_filter(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    Filter(image, k, target).write(report);
}
} // namespace hap::x64
