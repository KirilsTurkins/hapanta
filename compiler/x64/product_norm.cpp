#include "ir/product_norm.hpp"
#include "x64/generate.hpp"
#include "x64/integer_code.hpp"

namespace hap::x64 {
namespace {
// The squared Frobenius norm is a scalar observation of the product.
// RCX holds a norm::Frame. The generated leaf packs both operands and
// computes either tiles or pairs of Gram entries without storing C.
class ProductNorm : public IntegerCode {
    using Frame = norm::Frame;
    std::vector<size_t> failures;
    const bool pair_lines;
    void reject(uint8_t condition) {
        failures.push_back(branch(condition));
    }
    void multiply(Reg dst, Reg src) {
        rex(true, dst, src);
        emit({0x0f, 0xaf});
        byte(0xc0 | ((dst & 7) << 3) | (src & 7));
    }
    void reset(unsigned x) {
        regop(0xef, 1, x, x, x);
    }
    void quantize(Reg src, unsigned result) {
        // Four binary64 lanes round-trip through signed dwords. The
        // unordered comparison treats NaN as a failure. Signed zero can
        // lose its sign here because only the square is observable.
        wide = true;
        for (unsigned i = 0; i < 2; ++i) {
            load(i, Memory{src, -1, 0, 32 * i, {}});
            regop(0xe6, 1, i + 2, 0, i);     // vcvttpd2dq
            regop(0xe6, 2, i + 4, 0, i + 2); // vcvtdq2pd
            regop(0xc2, 1, i, i, i + 4);
            byte(4); // neq or unordered
            regop(0x56, 1, 12, 12, i);
        }
        wide = false;
        for (unsigned i : {2u, 3u}) {
            instruction(2, 0x1e, false, 4, 0, i);   // vpabsd
            instruction(2, 0x3f, false, 13, 13, 4); // vpmaxud, also catches INT_MIN
        }
        regop(0x6b, 1, result, 2, 3); // vpackssdw, valid after the range check
    }
    void maximum(Reg dst) {
        wide = true;
        instruction(2, 0x17, false, 12, 0, 12); // vptest
        reject(0x85);
        wide = false;
        for (auto perm : {0x4eu, 0xb1u}) {
            regop(0x70, 1, 0, 0, 13);
            byte(perm);
            instruction(2, 0x3f, false, 13, 13, 0);
        }
        regop(0x7e, 1, 13, 0, dst); // vmovd
        cmp(dst, INT16_MAX);
        reject(0x87);
    }
    void panel(unsigned source, Reg dst, Reg limit, Reg peak) {
        load(dx, cx, source);
        mov(r8, dst);
        wide = true;
        reset(12);
        reset(13);
        const auto row = bytes.size();
        quantize(dx, 6);
        Pack::store(6, Memory{r8, -1, 0, 0, {}});
        add(dx, 64);
        add(r8, 16);
        rr(0x39, r8, limit);
        resolve(branch(0x82), row);
        maximum(peak);
    }
    void pack_left() {
        load(si, cx, offsetof(Frame, a));
        load(di, cx, offsetof(Frame, b));
        load(r12, cx, offsetof(Frame, rows));
        load(r13, cx, offsetof(Frame, columns));
        load(r14, cx, offsetof(Frame, depth));
        // The two panels occupy adjacent slices of one allocation.
        panel(offsetof(Frame, left), si, di, bx);
        multiply(bx, r14);
    }
    void pack_tiles() {
        // Interleave B in pairs of rows. A single broadcast and packed
        // multiply-add then handle two contraction indices.
        load(dx, cx, offsetof(Frame, right));
        mov(r8, di);
        mov(r10, r14);
        reset(13);
        const auto pair = bytes.size();
        lea(r9, dx, 0, r13, 3);
        mov(r11, r9);
        const auto column = bytes.size();
        quantize(dx, 6);
        quantize(r9, 7);
        regop(0x61, 1, 4, 6, 7);
        regop(0x69, 1, 5, 6, 7);
        Pack::store(4, Memory{r8, -1, 0, 0, {}});
        Pack::store(5, Memory{r8, -1, 0, 16, {}});
        add(dx, 64);
        add(r9, 64);
        add(r8, 32);
        rr(0x39, dx, r11);
        resolve(branch(0x82), column);
        mov(dx, r9);
        sub(r10, 2);
        resolve(branch(0x85), pair);
        maximum(ax);

        // depth * max|A| * max|B| bounds every partial dot, including
        // negative prefixes. Each pair of squares fits a signed dword.
        multiply(ax, bx);
        cmp(ax, INT16_MAX);
        reject(0x87);
    }
    void broadcast(unsigned i) {
        Memory m{dx, -1, 0, 0, {}};
        if (i == 3)
            m.index = r15;
        else if (i != 0) {
            m.index = r14;
            m.scale = i - 1;
        }
        prefix(1, 0, &m, 2, false, 10);
        byte(0x58);
        modrm(10, m);
    }
    void tile(unsigned blocks) {
        for (unsigned i = 0; i < 4 * blocks; ++i)
            reset(i);
        mov(dx, si);
        lea(r8, di, 0, bp);
        auto head = bytes.size();
        for (unsigned b = 0; b < blocks; ++b)
            load(8 + b, Memory{r8, -1, 0, b * 32, {}});
        for (unsigned i = 0; i < 4; ++i) {
            broadcast(i);
            for (unsigned b = 0; b < blocks; ++b) {
                unsigned acc = i * blocks + b;
                regop(0xf5, 1, 11, 10, 8 + b);
                regop(0xfe, 1, acc, acc, 11);
            }
        }
        add(dx, 4);
        rr(0x01, r8, r13);
        rr(0x39, dx, bx);
        resolve(branch(0x82), head);

        // No subsequent operation can observe the order of lanes.
        for (unsigned i = 0; i < 4 * blocks; i += 2) {
            regop(0x6b, 1, 8, i, i + 1);
            regop(0xf5, 1, 8, 8, 8);
            regop(0x62, 1, 9, 8, 14);
            regop(0x6a, 1, 8, 8, 14);
            regop(0xd4, 1, 15, 15, 9);
            regop(0xd4, 1, 15, 15, 8);
        }
    }
    void reduce() {
        wide = true;
        reset(14);
        reset(15);
        shift(r13, 4, 2); // stride of a pair of rows of B, in bytes
        shift(r14, 4, 1); // stride of one row of A
        lea(r15, r14, 0, r14, 1);
        auto rows = bytes.size();
        lea(bx, si, 0, r14);
        zero(bp);
        cmp(r13, 64);
        auto only = branch(0x82);
        auto tiles = bytes.size();
        tile(2);
        add(bp, 64);
        lea(ax, bp, 32);
        rr(0x39, ax, r13);
        resolve(branch(0x82), tiles);
        rr(0x39, bp, r13);
        auto next = branch(0x84);
        here(only);
        tile(1);
        here(next);
        lea(si, si, 0, r14, 2);
        sub(r12, 4);
        resolve(branch(0x85), rows);

        horizontal(ax);
    }
    void horizontal(Reg result) {
        instruction(3, 0x19, false, 15, 0, 0);
        byte(1); // vextractf128
        wide = false;
        regop(0xd4, 1, 0, 0, 15);
        regop(0x70, 1, 1, 0, 0);
        byte(0x4e);
        regop(0xd4, 1, 0, 0, 1);
        instruction(1, 0x7e, true, 0, 0, result); // vmovq
    }
    // Dot two rows from the same signed-word panel. Each VPMADDWD
    // produces a pair of products with magnitude below 2^31. Widen it
    // before accumulation, since a whole row may exceed a signed dword.
    void gram_block(Reg p, Reg q, unsigned offset) {
        load(0, Memory{p, cx, 0, offset, {}});
        memop(0xf5, 1, 1, 0, Memory{q, cx, 0, offset, {}});
        instruction(3, 0x19, false, 1, 0, 4);
        byte(1);                              // vextractf128
        instruction(2, 0x25, false, 1, 0, 1); // vpmovsxdq
        instruction(2, 0x25, false, 4, 0, 4);
        regop(0xd4, 1, 2, 2, 1);
        regop(0xd4, 1, 3, 3, 4);
    }
    void gram_dot(Reg p, Reg q, Reg stride, Reg result) {
        wide = true;
        reset(2);
        reset(3);
        zero(cx);
        if (pair_lines) {
            // The stride is a positive multiple of 32. Keep the final
            // half line separate, including the case of one vector.
            mov(r8, stride);
            arithmetic(4, r8, -64);
            const auto one = branch(0x84);
            const auto head = bytes.size();
            gram_block(p, q, 0);
            gram_block(p, q, 32);
            add(cx, 64);
            rr(0x39, cx, r8);
            resolve(branch(0x82), head);
            rr(0x39, cx, stride);
            const auto complete = branch(0x84);
            here(one);
            gram_block(p, q, 0);
            here(complete);
        } else {
            const auto head = bytes.size();
            gram_block(p, q, 0);
            add(cx, 32);
            rr(0x39, cx, stride);
            resolve(branch(0x82), head);
        }
        regop(0xd4, 1, 15, 2, 3);
        horizontal(result);
    }
    void grams() {
        // Aᵀ is already packed. Store B row-major, with one continuous
        // row per contraction index. R10 points one past the last row.
        mov(r10, r13);
        multiply(r10, r14);
        lea(r10, di, 0, r10, 1);
        panel(offsetof(Frame, right), di, r10, ax);

        // G = (k max|A| max|B|)^2 m n bounds the absolute sum of every
        // expanded term. This covers signed cross terms as well as all
        // original dots, squares and additions. Overflow declines.
        multiply(ax, bx);
        for (auto factor : {ax, r12, r13}) {
            multiply(ax, factor);
            reject(0x80);
        }
        shift(ax, 5, 53);
        reject(0x85);

        shift(r12, 4, 1); // row strides in bytes
        shift(r13, 4, 1);
        zero(r15);
        const auto outer = bytes.size();
        mov(bp, si);
        mov(bx, di);
        mov(r11, r14);
        const auto inner = bytes.size();
        gram_dot(si, bp, r12, dx);
        gram_dot(di, bx, r13, ax);
        multiply(ax, dx);
        rr(0x01, r15, ax);
        rr(0x39, r11, r14);
        const auto diagonal = branch(0x84);
        rr(0x01, r15, ax); // the other triangle is identical
        here(diagonal);
        rr(0x01, bp, r12);
        rr(0x01, bx, r13);
        sub(r11, 1);
        resolve(branch(0x85), inner);
        rr(0x01, si, r12);
        rr(0x01, di, r13);
        sub(r14, 1);
        resolve(branch(0x85), outer);
        mov(ax, r15);
    }

  public:
    ProductNorm(obj::Image& os, Target host) : IntegerCode(os), pair_lines(host.l1_data_bytes >= 32768) {}
    void write(const std::string& name, Report& report) {
        enter(name, {si, di, bp, bx, r12, r13, r14, r15}, 0, 16);
        vex = true;
        pack_left();
        load(ax, cx, offsetof(Frame, layout));
        cmp(ax, int32_t(norm::Layout::gram));
        const auto gram = branch(0x84);
        pack_tiles();
        reduce();
        auto done = branch(0);
        here(gram);
        grams();
        auto observed = branch(0);
        for (auto fail : failures)
            here(fail);
        imm(ax, norm::declined);
        here(done);
        here(observed);
        clear_high();
        const auto size = leave();
        report.avx = report.avx2 = true;
        report.details.push_back(name +
                                 "  AVX2 exact product norm, paired 4x16 tiles, symmetric Gram pairs " +
                                 (pair_lines ? "32" : "16") + " words, bytes=" + std::to_string(size));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::ProductNorm&, Target target,
                 Report& report) {
    if (!target.avx2 || target.scalar)
        throw std::logic_error("product norm requires AVX2");
    ProductNorm(image, target).write(symbol, report);
}
} // namespace hap::x64
