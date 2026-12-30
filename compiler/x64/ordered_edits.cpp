#include "ir/ordered_edits.hpp"
#include "x64/generate.hpp"
#include "x64/integer_code.hpp"
#include <vector>

namespace hap::x64 {
namespace {
// Win64 leaf. RCX visits rows, RDX counts them, R8 emits bytes, R9
// points into private state. R10 and R11 hold index and magnitude.
class OrderedLoop : public IntegerCode {
    using Test = ir::Decision::Kind;
    using Version = ir::Version;
    const ir::OrderedEdits& plan;
    bool conserved;
    std::vector<size_t> done, failed;
    void read(Reg dst, unsigned offset) {
        rex(false, dst, cx);
        emit({0x0f, 0xb6});
        address(dst, cx, int32_t(offset));
    }
    void word_op(unsigned code) {
        byte(0x66);
        rex(false, r11, r9, r10);
        byte(code);
        address(r11, r9, 0, r10, 1);
    }
    void bounds() {
        if (plan.cells >= 256)
            return;
        unsigned active = 0, mask = 0;
        auto flush = [&] {
            if (!mask)
                return;
            byte(0xf7);
            address(0, cx, int32_t(active));
            word(mask);
            failed.push_back(branch(0x85));
            mask = 0;
        };
        for (auto offset : plan.checked_indices) {
            if (std::has_single_bit(plan.cells) && plan.stride >= 4) {
                if (mask && offset >= active + 4)
                    flush();
                if (!mask)
                    active = std::min(offset, plan.stride - 4);
                mask |= (256u - plan.cells) << ((offset - active) * 8);
            } else {
                byte(0x80);
                address(7, cx, int32_t(offset));
                byte(plan.cells);
                failed.push_back(branch(0x83));
            }
        }
        flush();
    }
    void move_to(const Version& old, const Version& next, const ir::Decision* sufficient) {
        size_t common = 0;
        while (common < old.size() && common < next.size() && old[common] == next[common])
            ++common;
        // The inverse of a successful edit restores a proved earlier
        // word. This remains true for repeated and coincident indices.
        for (auto i = old.size(); i > common;) {
            auto e = old[--i];
            read(r10, e.index);
            read(r11, e.amount);
            word_op(e.subtract ? 0x01 : 0x29);
        }
        for (auto i = common; i < next.size(); ++i) {
            auto e = next[i];
            const bool known = sufficient && i == old.size() && old.size() == common &&
                               e.index == sufficient->a && e.amount == sufficient->b;
            if (!known) {
                read(r10, e.index);
                read(r11, e.amount);
            }
            word_op(e.subtract ? 0x29 : 0x01);
            if (e.subtract ? !known : !conserved)
                failed.push_back(branch(0x82));
        }
    }
    void visit(unsigned id, const Version& current, const ir::Decision* sufficient = nullptr) {
        const auto& d = plan.branches.at(id);
        if (d.kind == Test::emit) {
            move_to(current, d.version, sufficient);
            if (plan.output != ir::OrderedEdits::Output::words) {
                emit({0x41, 0xc6, 0x00});
                byte(d.a);
            }
            done.push_back(branch(0));
            return;
        }
        if (d.kind == Test::equal) {
            byte(0x80);
            address(7, cx, int32_t(d.a));
            byte(d.b);
            auto no = branch(0x85);
            visit(d.yes, current, sufficient);
            here(no);
            visit(d.no, current, sufficient);
            return;
        }
        move_to(current, d.version, sufficient);
        read(r10, d.a);
        read(r11, d.b);
        word_op(0x39);
        auto less = branch(0x82);
        visit(d.no, d.version, &d);
        here(less);
        visit(d.yes, d.version);
    }

  public:
    OrderedLoop(obj::Image& os, const ir::OrderedEdits& k)
        : IntegerCode(os), plan(k), conserved(k.conserves()) {}
    void write(const std::string& label, Report& report) {
        auto begin = start(label);
        bounds();
        visit(unsigned(plan.branches.size() - 1), {});
        for (auto b : done)
            here(b);
        add(cx, int32_t(plan.stride));
        if (plan.output != ir::OrderedEdits::Output::words)
            add(r8, 1);
        sub(dx, 1);
        resolve(branch(0x85), begin);
        imm(ax, 1);
        byte(0xc3);
        if (!failed.empty()) {
            for (auto b : failed)
                here(b);
            zero(ax);
            byte(0xc3);
        }
        finish();
        report.details.push_back(label + "  ordered word edits, " +
                                 (conserved ? "conserved total" : "checked range") +
                                 ", bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::OrderedEdits& k, Target,
                 Report& report) {
    OrderedLoop(image, k).write(symbol, report);
}
} // namespace hap::x64
