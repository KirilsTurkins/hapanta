#pragma once
#include "x64/loops/scans.hpp"

namespace hap::x64::loops {
class MinPlus : public Scans {
    // Prev and next are distinct, even when a row points to itself.
    // The first pass borrows prev. Subsequent passes rotate two
    // private arrays and never write to the seed.
    void rotate_rows() {
        mov(r12, r13);
        mov(r13, bp);
        mov(bp, r12);
    }

    // Any positive degree. The two matrices have equal height and
    // extent. This path also admits negative weights and signed
    // distances, checking each candidate in the original width.
    void variable_degree() {
        mov(cx, dx);
        mov(ax, r8);
        zero(dx);
        emit({0xf7, 0xf1}); // div ecx
        rr(0x85, dx, dx);
        reject(0x85);
        mov(dx, cx);
        mov(r8, ax); // degree
        auto pass = bytes.size();
        zero(si);
        zero(ax);
        mov(r9, r8); // exclusive end of the current row
        auto row = bytes.size();
        load32(cx, r12, 0, si, 2);
        auto edge = bytes.size();
        load32(bx, r10, 0, ax, 2);
        rr(0x39, bx, dx);
        reject(0x83);
        load32(bx, r12, 0, bx, 2);
        operand(0x03, bx, r11, 0, ax, 2);
        reject(0x80);
        rr(0x39, cx, bx, false);
        select32(0xf, cx, bx);
        add(ax, 1);
        rr(0x39, ax, r9);
        resolve(branch(0x82), edge);
        store32(cx, r13, 0, si, 2);
        rr(0x01, r9, r8);
        add(si, 1);
        rr(0x39, si, dx);
        resolve(branch(0x82), row);
        rotate_rows();
        sub(di, 1);
        resolve(branch(0x85), pass);
        // Checked prefixes must run from the first source element.
        zero(r9);
        zero(si);
        auto sum = bytes.size();
        operand(0x03, r9, r12, 0, si, 2);
        reject(0x80);
        add(si, 1);
        rr(0x39, si, dx);
        resolve(branch(0x82), sum);
        signed_sum();
    }

    // Four-way rows and eight-vertex batches. A vertex can retain
    // its old distance, so the maximum seed bounds all later rows.
    // A nonnegative weight also makes zero an invariant lower bound.
    void limits(std::vector<size_t>& checks) {
        wide = true;
        for (auto v : {4u, 5u, 6u})
            regop(0xef, 1, v, v, v);
        zero(si);
        auto values = bytes.size();
        Pack::load(0, {r12, si, 2, 0, {}});
        instruction(2, 0x3f, false, 4, 4, 0);
        add(si, 8);
        rr(0x39, si, dx);
        resolve(branch(0x82), values);
        zero(si);
        auto edges = bytes.size();
        Pack::load(0, {r10, si, 2, 0, {}});
        Pack::load(2, {r11, si, 2, 0, {}});
        instruction(2, 0x3f, false, 5, 5, 0);
        instruction(2, 0x3f, false, 6, 6, 2);
        add(si, 8);
        rr(0x39, si, r8);
        resolve(branch(0x82), edges);
        horizontal32(ax, 5, 0x3f);
        rr(0x39, ax, dx);
        reject(0x83);
        horizontal32(cx, 4, 0x3f);
        horizontal32(ax, 6, 0x3f);
        rr(0x01, ax, cx);
        cmp(ax, INT32_MAX);
        checks.push_back(branch(0x87));
        emit({0x48, 0x0f, 0xaf, 0xca}); // imul rcx,rdx
        cmp(cx, INT32_MAX);
        checks.push_back(branch(0x87));
    }
    void gathered() {
        constant(11, [](unsigned i) { return (i >> 1) + 4 * (i & 1); });
        auto pass = bytes.size();
        regop(0xef, 1, 9, 9, 9);
        regop(0xef, 1, 10, 10, 10);
        zero(si);
        zero(ax);
        auto group = bytes.size();
        for (unsigned j = 0; j < 4; ++j) {
            Pack::load(1, {r10, ax, 0, j * 32, {}});
            regop(0x76, 1, 2, 2, 2);
            Memory src{r12, 1, 2, 0, {}};
            prefix(1, 2, &src, 2, false, j + 4);
            byte(0x92);
            modrm(j + 4, src);
            memop(0xfe, 1, j + 4, j + 4, {r11, ax, 0, j * 32, {}});
        }
        auto reduce_pairs = [&](unsigned v, unsigned a, unsigned b) {
            regop(0xc6, 0, 0, a, b);
            byte(0x88);
            regop(0xc6, 0, 1, a, b);
            byte(0xdd);
            instruction(2, 0x39, false, v, 0, 1);
        };
        reduce_pairs(4, 4, 5);
        reduce_pairs(6, 6, 7);
        reduce_pairs(4, 4, 6);
        instruction(2, 0x36, false, 4, 11, 4);
        Pack::load(5, {r12, si, 2, 0, {}});
        instruction(2, 0x39, false, 4, 4, 5);
        Pack::store(4, {r13, si, 2, 0, {}});
        regop(0xef, 1, 5, 5, 4);
        regop(0xeb, 1, 9, 9, 5);
        regop(0xfe, 1, 10, 10, 4);
        add(ax, 128);
        add(si, 8);
        rr(0x39, si, dx);
        resolve(branch(0x82), group);
        instruction(2, 0x17, false, 9, 0, 9);
        auto fixed = branch(0x84);
        rotate_rows();
        sub(di, 1);
        resolve(branch(0x85), pass);
        here(fixed);
        horizontal32(r9, 10, 0xfe);
    }
    // When the whole previous row fits in L1, issue four independent
    // loads, then combine the candidates in a balanced minimum tree.
    // BX accumulates evidence that another step might change the row.
    void resident(int32_t keys, int32_t weights) {
        auto pass = bytes.size();
        load(r10, ports, keys);
        load(r11, ports, weights);
        zero(si);
        zero(bx);
        constexpr Reg candidates[] = {ax, cx, r8, r9};
        auto row = bytes.size();
        for (int j = 0; j < 4; ++j)
            load32(candidates[j], r10, 4 * j);
        for (auto v : candidates)
            load32(v, r12, 0, v, 2);
        for (int j = 0; j < 4; ++j)
            operand(0x03, candidates[j], r11, 4 * j);
        auto least = [&](Reg a, Reg b) {
            rr(0x39, a, b, false);
            select32(7, a, b);
        };
        least(ax, cx);
        least(r8, r9);
        load32(cx, r12, 0, si, 2);
        least(ax, r8);
        least(ax, cx);
        rr(0x31, cx, ax, false);
        rr(0x09, bx, cx, false);
        store32(ax, r13, 0, si, 2);
        add(r10, 16);
        add(r11, 16);
        add(si, 1);
        rr(0x39, si, dx);
        resolve(branch(0x82), row);
        rotate_rows();
        rr(0x85, bx, bx);
        auto fixed = branch(0x84);
        sub(di, 1);
        resolve(branch(0x85), pass);
        here(fixed);
        zero(si);
        regop(0xef, 1, 4, 4, 4);
        auto sum = bytes.size();
        memop(0xfe, 1, 4, 4, {r12, si, 2, 0, {}});
        add(si, 8);
        rr(0x39, si, dx);
        resolve(branch(0x82), sum);
        horizontal32(r9, 4, 0xfe);
    }

  protected:
    explicit MinPlus(obj::Image& os) : Scans(os) {}
    unsigned data_cache = 0;
    unsigned outer_cache = 0;
    void equal_extent(Reg n, int32_t port) {
        operand(0x3b, n, ports, port + 8, none, 0, true);
        reject(0x85);
    }
    void neighbors(const ir::Aggregate& q, int32_t port, int32_t other, int32_t third, int32_t work) {
        load(dx, ports, third + 8);
        rr(0x85, dx, dx);
        reject(0x84);
        for (auto matrix : {port, other}) {
            operand(0x3b, dx, ports, int32_t(offsetof(loop::Frame, height)) + matrix / 2, none, 0, true);
            reject(0x85);
        }
        mov(ax, dx);
        shift(ax, 4, 1);
        equal_extent(ax, work);
        rr(0x85, r8, r8);
        reject(0x84);
        equal_extent(r8, other);
        load(r11, ports, other);
        load(r12, ports, third);
        load(r13, ports, work);
        lea(bp, r13, 0, dx, 2);
        imm(di, q.width);
        std::vector<size_t> checks, done;
        if (vex) {
            shift(ax, 4, 1);
            rr(0x39, r8, ax);
            checks.push_back(branch(0x85));
            emit({0xf6, 0xc2, 7});
            checks.push_back(branch(0x85));
            limits(checks);
            if (data_cache) {
                cmp(dx, int32_t(data_cache / 4));
                auto large = branch(0x87);
                resident(port, other);
                done.push_back(branch(0));
                here(large);
            }
            gathered();
            done.push_back(branch(0));
            wide = false;
        }
        for (auto p : checks)
            here(p);
        variable_degree();
        for (auto p : done)
            here(p);
    }
};
} // namespace hap::x64::loops
