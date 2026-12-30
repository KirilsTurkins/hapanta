#include "x64/rows.hpp"
#include "x64/generate.hpp"

#include <algorithm>
#include <array>

namespace hap::x64 {
// Each ZMM initially contains a consecutive part of a different row.
// Pair registers in a butterfly. The spare register becomes the first
// result of each pair, the first source becomes the next spare. There
// are no data moves between stages and no vector spills.
void RowTiles::transpose_tile(Formula formula) {
    const unsigned lanes = 64 / size(), group = 16 / size();
    const bool paired = formula == Formula::paired;
    if (formula == Formula::weighted)
        load(2, Memory{2});
    // The second matrix needs its own row base. Its columns advance
    // together with the first matrix, so the fourth home slot is free.
    if (paired)
        emit({0x4c, 0x89, 0x5c, 0x24, 0x20}); // save remaining k
    for (unsigned i = 0; i < lanes; ++i) {
        const auto base = i < 4 ? 1u : 10u;
        if (i && i % 4 == 0) {
            // lea r10,[base + r9*4], where r9 is a row stride in bytes.
            emit({uint8_t(i == 4 ? 0x4e : 0x4f), 0x8d, 0x14, uint8_t(i == 4 ? 0x89 : 0x8a)});
            if (paired) // lea r11,[rdx or r11 + r9*4]
                emit({uint8_t(i == 4 ? 0x4e : 0x4f), 0x8d, 0x1c, uint8_t(i == 4 ? 0x8a : 0x8b)});
        }
        regs[i] = 16 + i;
        load(regs[i], row(base, i % 4));
        if (paired)
            memop(producer, pp(), regs[i], regs[i], row(i < 4 ? 2 : 11, i % 4));
        if (formula == Formula::weighted)
            regop(producer, pp(), regs[i], weight_first ? 2 : regs[i], weight_first ? regs[i] : 2);
    }
    if (paired)
        emit({0x4c, 0x8b, 0x5c, 0x24, 0x20});
    unsigned spare = 1;
    auto pairs = [&](unsigned step, auto shuffle) {
        for (unsigned i = 0; i < lanes; ++i) {
            if (i & step)
                continue;
            const auto a = regs[i], b = regs[i + step];
            shuffle(spare, a, b, false);
            shuffle(b, a, b, true);
            std::swap(spare, regs[i]);
        }
    };
    pairs(1, [&](unsigned dst, unsigned a, unsigned b, bool high) {
        regop(high ? 0x15 : 0x14, pp(), dst, a, b); // unpack adjacent rows
    });
    if (!fp64) {
        pairs(2, [&](unsigned dst, unsigned a, unsigned b, bool high) {
            regop(0xc6, 0, dst, a, b);
            byte(high ? 0xee : 0x44); // select pairs within each 128-bit lane
        });
        for (unsigned i = 0; i < lanes; i += 4)
            std::swap(regs[i + 1], regs[i + 2]);
    }
    for (unsigned step : {group, group * 2}) {
        pairs(step, [&](unsigned dst, unsigned a, unsigned b, bool high) {
            prefix(1, a, nullptr, 3, false, dst, b);
            byte(0x23); // vshuff32x4 / vshuff64x2
            byte(0xc0 | ((dst & 7) << 3) | (b & 7));
            byte(high ? 0xdd : 0x88);
        });
    }
}
void RowTiles::consume(Formula formula, unsigned i, bool seed) {
    auto term = regs[i];
    if (formula == Formula::dot) {
        const Memory weight{2, -1, 0, i * size(), {}};
        prefix(pp(), term, &weight, 1, false, term, 0, 0x10); // EVEX.b, embedded broadcast
        byte(0x59);
        modrm(term, weight, size());
    } else if (formula == Formula::square || squared)
        regop(0x59, pp(), term, term, term);
    if (seed)
        copy(0, term);
    else
        regop(0x58, pp(), 0, 0, term);
}
void RowTiles::strides() {
    emit({0x4c, 0x8b, 0x4c, 0x24, 0x10, 0x49, 0xc1, 0xe1});
    byte(fp64 ? 3 : 2);
    emit({0x4b, 0x8d, 0x04, 0x49}); // rax = r9*3
}
// RCX is row 0, RDX the fixed vector for matrix-vector products.
// R8 is output, [rsp+8] remaining rows, [rsp+16] inner length.
// For a ragged k, consume a short prefix of the first *full* tile,
// then slide to its first unused column. No load crosses a row end.
// The steady loop has neither a mask nor a test per addition.
size_t RowTiles::tiles(Formula formula) {
    const auto lanes = 64 / size();
    wide = evex = true;
    emit({0x48, 0x83, 0x7c, 0x24, 0x08});
    byte(lanes);
    const auto few = branch(0x82);
    emit({0x48, 0x83, 0x7c, 0x24, 0x10});
    byte(lanes);
    const auto short_row = branch(0x82);
    strides();
    const auto next = bytes.size();
    emit({0x48, 0x89, 0x4c, 0x24, 0x18}); // A
    if (shared(formula))
        emit({0x48, 0x89, 0x54, 0x24, 0x20}); // B
    emit({0x4c, 0x8b, 0x5c, 0x24, 0x10});
    const auto tile = bytes.size();
    transpose_tile(formula);
    emit({0x4c, 0x3b, 0x5c, 0x24, 0x10});
    const auto subsequent = branch(0x85);
    consume(formula, 0, true);
    emit({0x45, 0x8d, 0x53, 0xff, 0x41, 0x83, 0xe2});
    byte(lanes - 1);
    emit({0x49, 0xff, 0xc2}); // r10 = (k-1)%lanes + 1
    std::array<size_t, 16> head{};
    for (unsigned i = 1; i < lanes; ++i) {
        emit({0x41, 0x83, 0xfa});
        byte(i);
        head[i] = branch(0x84);
        consume(formula, i, false);
    }
    for (unsigned i = 1; i < lanes; ++i)
        here(head[i]);
    emit({0x4a, 0x8d, 0x0c});
    byte(fp64 ? 0xd1 : 0x91); // rcx += prefix*size
    if (shared(formula) || formula == Formula::paired) {
        emit({0x4a, 0x8d, 0x14});
        byte(fp64 ? 0xd2 : 0x92);
    }
    emit({0x4d, 0x29, 0xd3});
    resolve(branch(0x85), tile);
    const auto only = branch(0);
    here(subsequent);
    for (unsigned i = 0; i < lanes; ++i)
        consume(formula, i, false);
    emit({0x48, 0x83, 0xc1, 0x40});
    if (shared(formula) || formula == Formula::paired)
        emit({0x48, 0x83, 0xc2, 0x40});
    emit({0x49, 0x83, 0xeb});
    byte(lanes);
    resolve(branch(0x85), tile);
    here(only);
    store(0, Memory{8, -1, 0, 0, {}});
    emit({0x49, 0x83, 0xc0, 0x40, 0x48, 0x8b, 0x4c, 0x24, 0x18});
    if (shared(formula))
        emit({0x48, 0x8b, 0x54, 0x24, 0x20});
    if (formula == Formula::paired) {
        // RDX has advanced one full row. Skip lanes-1 additional rows.
        if (lanes == 16)
            emit({0x4a, 0x8d, 0x14, 0xca});
        emit({0x4a, 0x8d, 0x14, 0x8a, 0x48, 0x01, 0xc2}); // +4 and +3 strides
    }
    for (unsigned i = 0; i < lanes / 8; ++i)
        emit({0x4a, 0x8d, 0x0c, 0xc9});
    emit({0x48, 0x83, 0x6c, 0x24, 0x08});
    byte(lanes);
    const auto finished = branch(0x84);
    emit({0x48, 0x83, 0x7c, 0x24, 0x08});
    byte(lanes);
    resolve(branch(0x83), next);
    here(few);
    here(short_row);
    wide = evex = false;
    return finished;
}

// Four independent scalar chains handle small matrices, short final
// groups and machines without the high volatile register bank.
void RowTiles::scalar_rows(Formula formula) {
    strides();
    scalar = true;
    auto group = [&](unsigned count) {
        const auto start = bytes.size();
        emit({0x4c, 0x8b, 0x5c, 0x24, 0x10});
        auto step = [&](bool first) {
            if (shared(formula))
                load(4, Memory{2, -1, 0, 0, {}});
            for (unsigned i = 0; i < count; ++i) {
                const auto item = row(1, i);
                if (!first && formula == Formula::sum) {
                    memop(0x58, pp(), i, i, item);
                    continue;
                }
                const auto term = first ? i : 5;
                if (formula == Formula::weighted) {
                    if (weight_first) {
                        if (!vex)
                            copy(term, 4);
                        memop(producer, pp(), term, 4, item);
                    } else {
                        load(term, item);
                        regop(producer, pp(), term, term, 4);
                    }
                    if (squared)
                        regop(0x59, pp(), term, term, term);
                } else if (formula == Formula::dot && vex)
                    memop(0x59, pp(), term, 4, item);
                else {
                    load(term, item);
                    if (formula == Formula::paired) {
                        memop(producer, pp(), term, term, row(2, i));
                        if (squared)
                            regop(0x59, pp(), term, term, term);
                    } else if (formula != Formula::sum)
                        regop(0x59, pp(), term, term, formula == Formula::dot ? 4 : term);
                }
                if (!first)
                    regop(0x58, pp(), i, i, term);
            }
            emit({0x48, 0x83, 0xc1});
            byte(size());
            if (shared(formula) || formula == Formula::paired) {
                emit({0x48, 0x83, 0xc2});
                byte(size());
            }
            emit({0x49, 0xff, 0xcb});
        };
        step(true);
        const auto single = branch(0x84);
        const auto inner = bytes.size();
        step(false);
        resolve(branch(0x85), inner);
        here(single);
        for (unsigned i = 0; i < count; ++i)
            store(i, Memory{8, -1, 0, i * size(), {}});
        emit({0x49, 0x83, 0xc0});
        byte(count * size());
        if (count == 4)
            emit({0x48, 0x01, 0xc1}); // A advanced one row, skip three more
        if (shared(formula))
            emit({0x4c, 0x29, 0xca});
        if (formula == Formula::paired && count == 4)
            emit({0x48, 0x01, 0xc2});
        emit({0x48, 0x83, 0x6c, 0x24, 0x08});
        byte(count);
        if (count == 4)
            emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x04});
        resolve(branch(count == 4 ? 0x83 : 0x85), start);
    };
    emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x04});
    const auto few = branch(0x82);
    group(4);
    emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x00});
    const auto finished = branch(0x84);
    here(few);
    group(1);
    here(finished);
    scalar = false;
}

// A standalone last-axis sum takes (left or null, data, out, {rows,k}).
// Earlier dimensions are independent and flatten into the row count.
void RowTiles::write(const ir::Kernel& k, Target target, Report& report) {
    const auto begin = start(k.symbol, k.visible);
    const auto formula = k.algorithm == ir::Algorithm::weighted_rows ? Formula::weighted
                         : !k.monad                                  ? Formula::paired
                         : k.nodes.size() == 1                       ? Formula::sum
                                                                     : Formula::square;
    fp64 = k.type == ir::Element::f64;
    vex = target.avx && !target.scalar;
    emit({0x4d, 0x8b, 0x11, 0x4d, 0x85, 0xd2});
    const auto empty = branch(0x84);
    emit({0x4c, 0x89, 0x54, 0x24, 0x08, 0x4d, 0x8b, 0x59, 0x08, 0x4d, 0x85, 0xdb});
    const auto nonzero = branch(0x85);
    regop(0x57, 0, 0, 0, 0);
    scalar = true;
    const auto zero = bytes.size();
    store(0, Memory{8, -1, 0, 0, {}});
    emit({0x49, 0x83, 0xc0});
    byte(size());
    emit({0x49, 0xff, 0xca});
    resolve(branch(0x85), zero);
    scalar = false;
    const auto filled = branch(0);
    here(nonzero);
    emit({0x4c, 0x89, 0x5c, 0x24, 0x10});
    if (formula == Formula::paired || formula == Formula::weighted) {
        const auto& term = k.nodes[2];
        const bool reversed = k.nodes[term.a].op == ir::Op::right;
        if (formula == Formula::weighted)
            weight_first = !reversed;
        if (formula == Formula::weighted || reversed)
            emit({0x48, 0x87, 0xca}); // RCX advances by rows
        producer = term.op == ir::Op::add   ? 0x58
                   : term.op == ir::Op::sub ? 0x5c
                   : term.op == ir::Op::mul ? 0x59
                                            : 0x5e;
        squared = k.nodes.size() == 4;
    } else
        emit({0x48, 0x89, 0xd1});
    size_t done = 0;
    if (vex)
        report.avx = true;
    if (vex && target.avx512f && target.avx512vl) {
        report.avx512f = report.avx512vl = true;
        done = tiles(formula);
    }
    scalar_rows(formula);
    if (done)
        here(done);
    here(filled);
    clear_high();
    here(empty);
    byte(0xc3);
    finish();
    report.details.push_back(
        k.symbol + (fp64 ? "  f64" : "  f32") + " ordered row sum" +
        (formula == Formula::paired     ? " paired inputs"
         : formula == Formula::weighted ? " shared row vector"
                                        : "") +
        (formula == Formula::square || squared ? " of squares" : "") +
        (done ? " register transpose rows=" + std::to_string(64 / size()) : " independent rows=4") +
        " bytes=" + std::to_string(bytes.size() - begin));
}

void emit_rows(obj::Image& os, const ir::Kernel& k, Target target, Report& report) {
    RowTiles(os).write(k, target, report);
}
} // namespace hap::x64
