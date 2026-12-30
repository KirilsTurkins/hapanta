#include "x64/generate.hpp"
#include "x64/panel.hpp"

namespace hap::x64 {
namespace {
// Windows x64 entry, RCX = A, RDX = B, R8 = C, R9 points at {m,k,n}.
// RAX is the column, R10 the current B panel, R11 the contraction index.
// The caller's home area holds the remaining row count and k. No calls,
// stack adjustment, or use of nonvolatile registers in the entry itself.
// A separate panel routine owns the nonvolatile registers on narrow hosts.
class Matrix : public Panel {
    unsigned lanes;
    bool panels;
    std::vector<size_t> covered;
    unsigned scale() const {
        return fp64 ? 3 : 2;
    }
    void broadcast() {
        replicate(4, Memory{1, 11, scale(), 0, {}});
    }
    void integer_term(unsigned dst, const Memory& b, bool pair) {
        if (wide) {
            prefix(1, 4, &b, 2, false, dst);
            byte(0x40); // vpmulld
            modrm(dst, b);
            return;
        }
        // SSE2 has PMULUDQ for even lanes. The low dword of a
        // product is independent of the signedness of its operands.
        if (pair)
            memop(0x10, 3, dst, 0, b); // exactly two dwords
        else
            load(dst, b);
        if (!scalar) {
            regop(0x70, 1, 3, 0, dst);
            byte(0xf5);
        }
        regop(0xf4, 1, dst, dst, 4);
        if (!scalar) {
            regop(0xf4, 1, 3, 3, 4);
            regop(0xc6, 0, dst, dst, 3);
            byte(0x88);
            regop(0x70, 1, dst, 0, dst);
            byte(0xd8);
        }
    }
    void term(unsigned blocks, unsigned stride, bool first) {
        broadcast();
        for (unsigned j = 0; j < blocks; ++j) {
            Memory b{10, -1, 0, j * stride, {}};
            const unsigned product = first ? j : 5;
            const auto pair = stride == 8 && !fp64 && !scalar;
            if (dword)
                integer_term(product, b, pair);
            else if (pair) {
                memop(0x10, 3, product, 0, b);
                regop(0x59, pp(), product, product, 4);
            } else if (vex)
                memop(0x59, pp(), product, 4, b);
            else {
                load(product, b);
                regop(0x59, pp(), product, product, 4);
            }
            if (!first)
                accumulate(j, product);
        }
    }
    void available(unsigned step) {
        emit({0x4d, 0x89, 0xca, 0x49, 0x29, 0xc2, 0x49, 0x83, 0xfa});
        byte(step); // n - column
    }
    void columns(unsigned width, unsigned blocks, bool finish = false) {
        const unsigned step = width * blocks, stride = width * size();
        available(step);
        const auto skip = branch(0x82);
        const auto outer = bytes.size();
        emit({0x4c, 0x8d, 0x14});
        byte((scale() << 6) | 2); // lea r10,[rdx+rax*size]
        emit({0x45, 0x31, 0xdb}); // k index
        emit({0x48, 0x83, 0x7c, 0x24, 0x10, 0x00});
        const auto zero = branch(0x84);
        term(blocks, stride, true);
        emit({0x49, 0xff, 0xc3, 0x4c, 0x3b, 0x5c, 0x24, 0x10});
        const auto done = branch(0x83);
        const auto inner = bytes.size();
        emit({0x4f, 0x8d, 0x14});
        byte((scale() << 6) | 0x0a); // r10 += n*size
        term(blocks, stride, false);
        emit({0x49, 0xff, 0xc3, 0x4c, 0x3b, 0x5c, 0x24, 0x10});
        resolve(branch(0x82), inner);
        const auto final = branch(0);
        here(zero);
        for (unsigned j = 0; j < blocks; ++j)
            regop(0x57, 0, j, j, j);
        here(final);
        here(done);
        if (stride == 8 && !fp64 && !scalar)
            memop(0x11, 3, 0, 0, mem(8));
        else
            for (unsigned j = 0; j < blocks; ++j)
                store(j, mem(8, j * stride));
        add_index(step);
        available(step);
        resolve(branch(0x83), outer);
        here(skip);
        if (finish) {
            // Output rows are disjoint from both inputs. A final full pack
            // placed against the right edge can rewrite a few complete
            // cells with exactly the same ordered products and adds.
            emit({0x4d, 0x85, 0xd2});
            covered.push_back(branch(0x84));
            compare(step);
            const auto narrow = branch(0x82);
            emit({0x49, 0x8d, 0x41});
            byte(256 - step); // lea rax,[r9-step]
            resolve(branch(0), outer);
            here(narrow);
        }
    }

  public:
    Matrix(obj::Image& os, ir::Element type, Target target) : Panel(os) {
        dword = type == ir::Element::i32;
        fp64 = type == ir::Element::f64;
        vex = (dword ? target.avx2 : target.avx) && !target.scalar;
        panels = vex && target.avx512f && target.avx512vl;
        lanes = target.scalar ? 1 : (vex && target.avx512f ? 64u : vex ? 32u : 16u) / size();
    }
    void write(const ir::Kernel& k, Report& report) {
        const auto begin = start(k.symbol, k.visible);
        emit({0x4d, 0x8b, 0x11, 0x4d, 0x85, 0xd2});
        const auto no_rows = branch(0x84);
        std::string shared;
        if (!panels && lanes > 1 && lanes * size() <= 32 && (!dword || vex)) {
            // Jump before adjusting the stack. A vector product, single
            // row or short row pays no vector save and restore traffic.
            emit({0x4d, 0x8b, 0x59, 0x08, 0x4d, 0x8b, 0x49, 0x10}); // r11=k, r9=n
            compare(lanes);
            const auto few = branch(0x82);
            emit({0x49, 0x83, 0xfa, 0x02});
            const auto single = branch(0x82);
            emit({0x4d, 0x85, 0xdb});
            shared = "$panel_" + k.symbol;
            emit({0x0f, 0x85}); // jne to separately aligned entry
            ref(shared);
            here(single);
            here(few);
            emit({0x4c, 0x89, 0x54, 0x24, 0x08, 0x4c, 0x89, 0x5c, 0x24, 0x10});
        } else {
            emit({0x4c, 0x89, 0x54, 0x24, 0x08, 0x4d, 0x8b, 0x51, 0x08, 0x4c, 0x89, 0x54, 0x24, 0x10});
            emit({0x4d, 0x8b, 0x49, 0x10});
        }
        emit({0x4d, 0x85, 0xc9});
        const auto no_cols = branch(0x84);
        size_t vector_done = 0, vector_tail = 0;
        if (!dword) {
            compare(1);
            const auto matrix = branch(0x85);
            emit({0x48, 0x83, 0x7c, 0x24, 0x10, 0x00});
            const auto empty_k = branch(0x84);
            if (panels)
                vector_done = tiles(Formula::dot);
            scalar_rows(Formula::dot);
            vector_tail = branch(0);
            here(empty_k);
            here(matrix);
        }
        size_t finished = 0;
        if (panels) {
            report.avx512vl = true;
            wide = evex = true;
            finished = panel_rows();
        }
        const auto row = bytes.size();
        emit({0x31, 0xc0});
        if (lanes > 1) {
            wide = vex;
            evex = lanes * size() == 64;
            if (vex)
                report.avx = true;
            if (evex)
                report.avx512f = true;
            if (vex && dword)
                report.avx2 = true;
            if (vex || !dword)
                columns(lanes, 4);
            columns(lanes, 2);
            columns(lanes, 1, true);
            if (evex) {
                evex = false;
                columns(lanes / 2, 1, true);
            }
            if (wide) {
                wide = false;
                columns(16 / size(), 1, true);
            }
            if (!fp64)
                columns(2, 1, true);
        }
        wide = false;
        scalar = true;
        columns(1, 1);
        for (auto jump : covered)
            here(jump);
        emit({0x4c, 0x8b, 0x5c, 0x24, 0x10, 0x4a, 0x8d, 0x0c});
        byte((scale() << 6) | 0x19);
        emit({0x4f, 0x8d, 0x04});
        byte((scale() << 6) | 0x08);
        emit({0x48, 0xff, 0x4c, 0x24, 0x08});
        resolve(branch(0x85), row);
        if (finished)
            here(finished);
        if (vector_done)
            here(vector_done);
        if (vector_tail)
            here(vector_tail);
        clear_high();
        here(no_cols);
        here(no_rows);
        byte(0xc3);
        finish();
        if (!shared.empty())
            narrow_rows(shared, lanes);
        const auto tile = lanes == 1 ? 1 : lanes * (panels ? 5 : dword && !vex ? 2 : 4);
        report.details.push_back(k.symbol +
                                 (dword  ? "  i32 guarded"
                                  : fp64 ? "  f64"
                                         : "  f32") +
                                 " contraction  ordered k, column lanes=" + std::to_string(lanes) +
                                 (panels            ? " 3-row reuse, masked tail up to five packs"
                                  : !shared.empty() ? " 2/3-row reuse, saved XMM6-13"
                                                    : "") +
                                 (dword    ? ""
                                  : panels ? ", matrix-vector register transpose"
                                           : " matrix-vector independent rows") +
                                 (lanes > 1 ? " final pack at row edge" : "") + " tile=" +
                                 std::to_string(tile) + " bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_matrix(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    Matrix(image, k.type, target).write(k, report);
}
} // namespace hap::x64
