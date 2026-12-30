#include "common/exact_line.hpp"
#include "x64/generate.hpp"
#include "x64/integer_code.hpp"

namespace hap::x64 {
namespace {
// Prove all scaled terms integral while accumulating a speculative
// sum and the maximum magnitude of each operand. A mismatched scale,
// infinity or a bound beyond binary64's exact integers causes replay.
class ExactLine final : public IntegerCode {
    using Frame = line::Frame;
    using Partial = line::Partial;
    const bool dot;
    void reset(unsigned dst) {
        regop(0xef, 1, dst, dst, dst);
    }
    void column(unsigned dst, Reg src, bool singles) {
        const Memory element{src, r8, singles ? 2u : 3u, 0, {}};
        if (singles)
            memop(0x5a, 0, dst, 0, element); // vcvtps2pd
        else
            Pack::load(dst, element);
        regop(0x59, 1, dst, dst, 8 + dst); // scale to integral units
        instruction(3, 0x09, false, 2, 0, dst);
        byte(8); // vroundpd nearest
        regop(0xc2, 1, 2, dst, 2);
        byte(4); // not equal or unordered
        regop(0x56, 1, 3, 3, 2);
        regop(0x54, 1, 2, dst, 7);
        regop(0x5f, 1, 5 + dst, 5 + dst, 2);
    }
    void collect(bool singles) {
        const auto top = bytes.size();
        sub(r8, 4);
        column(0, r9, singles);
        if (dot) {
            column(1, r10, singles);
            regop(0x59, 1, 0, 0, 1);
        }
        regop(0x58, 1, 4, 4, 0);
        rr(0x85, r8, r8);
        resolve(branch(0x85), top);
    }

  public:
    ExactLine(obj::Image& os, bool dyad) : IntegerCode(os), dot(dyad) {}
    void write(const std::string& label, Report& report) {
        enter(label, {}, 0, dot ? 10 : 9);
        vex = wide = fp64 = true;
        reset(3);
        reset(4);
        reset(5);
        constant(7, [](unsigned i) { return (i & 1) ? 0x7fffffffu : UINT32_MAX; });
        load(r8, cx, offsetof(Frame, count));
        load(r9, cx, offsetof(Frame, right));
        load(r10, cx, offsetof(Frame, left));
        zero(ax);
        rr(0x85, r10, r10);
        const auto wrong_arity = branch(dot ? 0x84 : 0x85);
        replicate(8, {cx, -1, 0, offsetof(Frame, right_scale), {}});
        if (dot) {
            reset(6);
            replicate(9, {cx, -1, 0, offsetof(Frame, left_scale), {}});
        }
        load(ax, cx, offsetof(Frame, width));
        cmp(ax, sizeof(float));
        const auto single = branch(0x84);
        collect(false);
        const auto checked = branch(0);
        here(single);
        collect(true);
        here(checked);
        Pack::store(4, {dx, -1, 0, offsetof(Partial, sum), {}});
        Pack::store(5, {dx, -1, 0, offsetof(Partial, right_peak), {}});
        if (dot)
            Pack::store(6, {dx, -1, 0, offsetof(Partial, left_peak), {}});
        zero(ax);
        instruction(2, 0x17, false, 3, 0, 3); // vptest
        emit({0x0f, 0x94, 0xc0});             // sete al
        here(wrong_arity);
        clear_high();
        const auto size = leave();
        report.avx = report.avx2 = true;
        report.details.push_back(label + "  AVX2 scaled exact " + (dot ? "dot product" : "line sum") +
                                 ", binary32 and binary64, bytes=" + std::to_string(size));
    }
};
} // namespace

void emit_exact_line(obj::Image& image, const std::string& label, bool dyad, Report& report) {
    ExactLine(image, dyad).write(label, report);
}
} // namespace hap::x64
