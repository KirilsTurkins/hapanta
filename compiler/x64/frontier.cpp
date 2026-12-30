#include "ir/frontier.hpp"
#include "x64/generate.hpp"
#include "x64/integer_code.hpp"

namespace hap::x64 {
namespace {
// Horizontal differences between adjacent scores are -1, 0 or +1.
// Keep the two nonzero cases in disjoint bit planes. A carry through
// consecutive +1 edges propagates a zero-cost diagonal across a row.
// HP and HN are the corresponding changes in the vertical direction.
class FrontierCode final : public IntegerCode {
    // AX equality, R10 positive, R11 negative. Across adjacent words
    // retain the addition carry and both shift carries independently.
    void advance(bool multiple) {
        mov(bx, ax);
        rr(0x09, bx, r11); // XV = equality | negative
        mov(si, ax);
        rr(0x21, si, r10);
        if (multiple) {
            bit0(r12);
            rr(0x11, si, r10); // adc
            carry(r12);
        } else
            rr(0x01, si, r10);
        rr(0x31, si, r10);
        rr(0x09, si, ax); // XH = ((equality & positive) + positive) ^ positive | equality
        mov(ax, si);
        rr(0x09, ax, r10);
        invert(ax);
        rr(0x09, ax, r11); // HP = negative | ~(XH | positive)
        rr(0x21, si, r10); // HN = positive & XH
        if (multiple) {
            bit0(r13);
            rr(0x11, ax, ax);
            carry(r13);
            bit0(r14);
            rr(0x11, si, si);
            carry(r14);
        } else {
            emit({0x48, 0x8d, 0x44, 0x00, 0x01}); // lea rax,[rax+rax+1]
            rr(0x01, si, si);
        }
        mov(r10, bx);
        rr(0x09, r10, ax);
        invert(r10);
        rr(0x09, r10, si);
        mov(r11, bx);
        rr(0x21, r11, ax);
    }
    void next(size_t dest) {
        add(dx, 8);
        sub(r8, 1);
        resolve(branch(0x85), dest);
    }

  public:
    explicit FrontierCode(obj::Image& os) : IntegerCode(os) {}
    void write(const std::string& name, Report& report) {
        // RCX interleaved positive/negative words, RDX equality rows,
        // R8 nonzero batch length, R9 nonzero words per row.
        enter(name, {bx, bp, si, di, r12, r13, r14, r15});
        cmp(r9, 1);
        auto extended = branch(0x85);
        load(r10, cx);
        load(r11, cx, 8);
        const auto row = bytes.size();
        load(ax, dx);
        load(ax, ax);
        advance(false);
        next(row);
        store(r10, cx);
        store(r11, cx, 8);
        auto done = branch(0);

        here(extended);
        const auto rows = bytes.size();
        zero(r12);
        imm(r13, 1);
        zero(r14);
        mov(r15, r9);
        mov(di, cx);
        load(bp, dx);
        const auto words = bytes.size();
        load(r10, di);
        load(r11, di, 8);
        load(ax, bp);
        advance(true);
        store(r10, di);
        store(r11, di, 8);
        add(di, 16);
        add(bp, 8);
        sub(r15, 1);
        resolve(branch(0x85), words);
        next(rows);
        here(done);
        const auto length = leave();
        report.details.push_back(name + "  bit-parallel minimum-cost frontier, 64 columns per word, bytes=" +
                                 std::to_string(length));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& name, const ir::Frontier&, Target, Report& report) {
    FrontierCode(image).write(name, report);
}
} // namespace hap::x64
