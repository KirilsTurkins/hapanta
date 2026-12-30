#include "x64/float.hpp"

namespace hap::x64 {
// On wide arrays a vertical walk can use one small part of a page and
// then discard it from the cache before reaching the next column tile.
// Visit complete rows instead, keeping the previous row of partials hot.
// Only emit the extra loop for small producers to bound instruction size.
bool FloatMap::dual_axis() const {
    return (k.algorithm == ir::Algorithm::axis_sum || k.algorithm == ir::Algorithm::axis_scan) &&
           !plan.spills && k.nodes.size() <= 8;
}

void FloatMap::row_loop(bool first, unsigned lanes, unsigned blocks) {
    const auto count = lanes * blocks;
    compare(count);
    const auto skip = branch(0x82);
    const auto head = bytes.size();
    for (unsigned j = 0; j < blocks; ++j) {
        const auto d = j * lanes * size();
        if (!first && vex && k.nodes.size() == 1 && k.nodes[0].op == ir::Op::right) {
            load(5, mem(8, d));
            memop(0x58, pp(), 5, 5, mem(2, d));
            store(5, mem(11, d));
            continue;
        }
        const auto term = compute(d);
        if (first)
            store(term, mem(8, d));
        else {
            load(5, mem(8, d));
            regop(0x58, pp(), 5, 5, term);
            store(5, mem(11, d));
        }
    }
    add_index(count);
    decrement(count);
    if (count > 1)
        compare(count);
    resolve(branch(count == 1 ? 0x85 : 0x83), head);
    here(skip);
}

void FloatMap::row_pass(bool first) {
    emit({0x31, 0xc0, 0x4d, 0x89, 0xd1}); // column = 0, remaining = stride
    if (plan.lanes == 1) {
        scalar = true;
        if (!first && plan.unroll > 1)
            row_loop(false, 1, plan.unroll);
        row_loop(first, 1, 1);
        scalar = false;
        return;
    }
    wide = vex;
    evex = plan.lanes * size() == 64;
    if (!first && plan.unroll > 1)
        row_loop(false, plan.lanes, plan.unroll);
    row_loop(first, plan.lanes, 1);
    if (evex) {
        evex = false;
        row_loop(first, plan.lanes / 2, 1);
    }
    wide = false;
    scalar = true;
    row_loop(first, 1, 1);
    scalar = false;
}

void FloatMap::row_stream(unsigned frame) {
    row_pass(true); // seed, including singleton -0
    emit({0x49, 0xff, 0xcb});
    auto single = branch(0x84);
    emit({0x4c, 0x89, 0x9c, 0x24});
    word(frame + 8);
    const auto row = bytes.size();
    const auto scale = fp64 ? 0xc0u : 0x80u;
    if (!k.monad && !k.broadcast) {
        emit({0x4a, 0x8d, 0x0c});
        byte(scale | 0x11);
    } // rcx += stride
    emit({0x4a, 0x8d, 0x14});
    byte(scale | 0x12); // rdx += stride
    if (k.algorithm == ir::Algorithm::axis_scan) {
        emit({0x4f, 0x8d, 0x1c});
        byte(scale | 0x10); // r11 = r8 + stride
    } else
        emit({0x4d, 0x89, 0xc3}); // r11 = r8, update just the partials
    row_pass(false);
    if (k.algorithm == ir::Algorithm::axis_scan)
        emit({0x4d, 0x89, 0xd8});
    emit({0x48, 0xff, 0x8c, 0x24});
    word(frame + 8);
    resolve(branch(0x85), row);
    here(single);
}

bool FloatMap::axis() const {
    return k.algorithm == ir::Algorithm::axis_sum || k.algorithm == ir::Algorithm::axis_scan ||
           k.algorithm == ir::Algorithm::sliding_sum || k.algorithm == ir::Algorithm::outer_sum;
}

void FloatMap::column() {
    emit({0x4c, 0x89, 0xd0, 0x4c, 0x29, 0xc8}); // rax = stride - columns remaining
}

// A tile contains up to four independent packs of columns. Even if
// the producer is a whole expression, only its current pack and the
// accumulators are live. Each lane sees rows in increasing order.
void FloatMap::column_loop(unsigned frame, unsigned lanes, unsigned blocks) {
    const auto count = lanes * blocks;
    const bool prefix = k.algorithm == ir::Algorithm::axis_scan;
    compare(count);
    auto skip = branch(0x82);
    auto head = bytes.size();
    column();
    const bool outer = k.algorithm == ir::Algorithm::outer_sum;
    if (outer) {
        emit({0x48, 0x8b, 0x8c, 0x24});
        word(frame + 16);
    } // restart left vector
    emit({0x4c, 0x8b, 0x9c, 0x24});
    word(frame + 8); // rows from the caller home space
    const auto hold = cache_outer && evex;
    if (hold)
        for (unsigned j = 0; j < blocks; ++j)
            load(16 + j, mem(2, j * 64));
    auto step = [&](bool first) {
        if (hold)
            replicate(20, Memory{1});
        for (unsigned j = 0; j < blocks; ++j) {
            const auto dst = 5u - j, d = j * lanes * size();
            if (vex && k.nodes.size() == 1 && k.nodes[0].op == ir::Op::right) {
                if (first)
                    load(dst, mem(2, d));
                else
                    memop(0x58, pp(), dst, dst, mem(2, d));
                if (prefix)
                    store(dst, mem(8, d));
                continue;
            }
            // VEX/SSE expressions under pressure may clobber both
            // scratch registers. Protect the one live accumulator.
            const bool protect = !first && !evex && plan.spills;
            if (protect)
                store(dst, Memory::stack(plan.spills * 32));
            if (hold)
                stationary = 16 + j;
            const auto term = compute(d);
            stationary = 0;
            if (protect)
                load(dst, Memory::stack(plan.spills * 32));
            if (first)
                copy(dst, term);
            else
                regop(0x58, pp(), dst, dst, term);
            if (prefix)
                store(dst, mem(8, d));
        }
    };
    step(true);
    emit({0x49, 0xff, 0xcb});
    const auto only = branch(0x84);
    const auto row = bytes.size();
    // A window matrix has a virtual row stride of one element.
    if (k.algorithm == ir::Algorithm::sliding_sum)
        add_index(1);
    else if (outer) {
        emit({0x48, 0x83, 0xc1});
        byte(size());
    } // advance only the broadcast scalar
    else
        emit({0x4c, 0x01, 0xd0}); // rax += stride
    step(false);
    emit({0x49, 0xff, 0xcb});
    resolve(branch(0x85), row);
    here(only);
    if (!prefix) {
        column();
        for (unsigned j = 0; j < blocks; ++j)
            store(5u - j, mem(8, j * lanes * size()));
    }
    decrement(count);
    if (count > 1)
        compare(count);
    resolve(branch(count == 1 ? 0x85 : 0x83), head);
    here(skip);
    if (lanes > 1 && blocks == 1) {
        // With disjoint output each column can be recomputed from its
        // original inputs. Finish an incomplete pack at the right edge
        // without walking the matrix once per leftover scalar column.
        // A single column already costs just one walk. Prefer the
        // scalar loop for it to avoid a whole extra unaligned load.
        compare(1);
        const auto complete = branch(0x86);
        emit({0x49, 0x83, 0xfa});
        byte(lanes);
        const auto narrow = branch(0x82);
        emit({0x41, 0xb9});
        word(lanes);
        resolve(branch(0), head);
        here(complete);
        here(narrow);
    }
}

// RCX/RDX = row-major sources, R8 = output, R9 = {rows, columns}.
// R10 keeps the original row stride. R9 becomes columns remaining.
void FloatMap::run_axis(unsigned frame, Report& report) {
    emit({0x4d, 0x8b, 0x19, 0x4d, 0x8b, 0x51, 8, 0x4d, 0x89, 0xd1});
    emit({0x4d, 0x85, 0xdb});
    const auto nonempty = branch(0x85);
    if (k.algorithm == ir::Algorithm::axis_sum || k.algorithm == ir::Algorithm::outer_sum) {
        emit({0x4d, 0x85, 0xc9});
        auto empty = branch(0x84);
        regop(0x57, 0, 0, 0, 0);
        scalar = true;
        auto zero = bytes.size();
        store(0, mem(8));
        add_index(1);
        decrement(1);
        resolve(branch(0x85), zero);
        scalar = false;
        here(empty);
    }
    auto done = branch(0);
    here(nonempty);
    if (k.algorithm == ir::Algorithm::outer_sum) {
        emit({0x48, 0x89, 0x8c, 0x24});
        word(frame + 16);
    }
    size_t complete = 0;
    if (dual_axis()) {
        // Actual extents arrive at call time. Their product was checked
        // before any interior buffer was acquired.
        emit({0x49, 0x81, 0xfa});
        word(row_threshold.columns);
        auto narrow = branch(0x82);
        emit({0x4c, 0x89, 0xd8, 0x49, 0x0f, 0xaf, 0xc2});
        emit({0x48, 0x3d});
        word(row_threshold.elements);
        auto small = branch(0x82);
        row_stream(frame);
        complete = branch(0);
        here(narrow);
        here(small);
    }
    emit({0x4c, 0x89, 0x9c, 0x24});
    word(frame + 8);
    if (plan.lanes > 1) {
        wide = vex;
        evex = plan.lanes * size() == 64;
        if (vex)
            report.avx = true;
        if (evex) {
            report.avx512f = true;
            if (plan.spills || cache_outer)
                report.avx512vl = true;
        }
        if (plan.unroll > 1)
            column_loop(frame, plan.lanes, plan.unroll);
        column_loop(frame, plan.lanes, 1);
        if (evex) {
            evex = false;
            column_loop(frame, plan.lanes / 2, 1);
        }
    }
    wide = false;
    scalar = true;
    if (plan.lanes == 1 && plan.unroll > 1)
        column_loop(frame, 1, plan.unroll);
    column_loop(frame, 1, 1);
    if (complete)
        here(complete);
    here(done);
    clear_high();
}
} // namespace hap::x64
