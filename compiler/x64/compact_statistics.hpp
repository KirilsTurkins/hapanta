#pragma once
#include "ir/plane_pairs.hpp"
#include "x64/thresholds.hpp"
#include <cstddef>

namespace hap::x64 {
// A narrower primary column permits more observations per memory
// operation. The descriptor and the runtime agree on the element
// width before either input is accessed. All totals are ordinary
// signed dwords again on exit, ready for the checked scalar formula.
class CompactStatistics : public PackedCounts {
    using Format = StatisticsFormat;
    static Memory bytes_at(unsigned plane, unsigned offset) {
        return {10 + plane, 0, 0, offset, {}};
    }
    void mask_tail(unsigned dst) {
        memop(0xdb, 1, dst, dst, {9, -1, 0, unsigned(offsetof(StatisticsFrame, tail)), {}});
    }
    void product_bytes(const ir::Statistics& p, unsigned offset, bool tail) {
        for (unsigned j = 0; j < 2; ++j) {
            load(6 + j, bytes_at(j, offset));
            if (tail)
                mask_tail(6 + j);
        }
        // Both inputs are at most 127. Two products fit one signed
        // word. The next paired addition widens before accumulating.
        instruction(2, 0x04, false, 8, 6, 7);
        regop(0xf5, 1, 8, 8, 5);
        for (unsigned j = 0; j < p.totals.size(); ++j) {
            auto term = p.cells[p.totals[j].cell];
            if (term.op == ir::ElementOp::mul)
                regop(0xfe, 1, j, j, 8);
            else {
                regop(0xf6, 1, 9, 6 + term.a, 4);
                regop(0xfe, 1, j, j, 9);
            }
        }
    }
    void selected_bytes(const ir::PlanePair& pair, unsigned offset, bool tail) {
        // x < t iff unsigned saturated x-(t-1) is zero.
        load(6, bytes_at(pair.plane ^ 1, offset));
        regop(0xd8, 1, 6, 6, 5);
        regop(0x74, 1, 6, 6, 4);
        memop(0xdb, 1, 6, 6, bytes_at(pair.plane, offset));
        if (tail)
            mask_tail(6);
        regop(0xf6, 1, 6, 6, 4);
        regop(0xfe, 1, offset / 32, offset / 32, 6);
    }
    void square_words(const ir::PlanePair& pair, unsigned offset, bool tail) {
        load(6, bytes_at(0, offset));
        load(7, bytes_at(1, offset));
        // Interleave corresponding observations. The signed-word
        // bound also proves that the sum of both squares fits i32.
        for (unsigned j = 0; j < 2; ++j) {
            auto t = 8 + j;
            regop(j ? 0x69 : 0x61, 1, t, 6, 7);
            regop(0xf5, 1, t, t, t);
            regop(0x66, 1, t, pair.reverse ? t : 5, pair.reverse ? 5 : t);
        }
        if (tail) {
            // Packing undoes the two lane-local interleaves. Apply
            // the mask to the predicate, since zero can itself pass.
            regop(0x6b, 1, 8, 8, 9);
            mask_tail(8);
            regop(0xf5, 1, 8, 8, 4);
            regop(0xfa, 1, 0, 0, 8);
        } else {
            regop(0xfa, 1, offset / 32, offset / 32, 8);
            regop(0xfa, 1, offset / 32, offset / 32, 9);
        }
    }

  protected:
    explicit CompactStatistics(obj::Image& os) : PackedCounts(os) {}
    size_t compact_columns(const ir::Statistics& p, const ir::PlanePair& pair) {
        const auto format = pair.format(p);
        if (format == Format::native)
            return 0;
        emit({0x41, 0x83});
        modrm(7, {9, -1, 0, unsigned(offsetof(StatisticsFrame, packed)), {}});
        byte(0);
        auto native = branch(0x84);
        // R10 and R11 hold column bases. RAX and RDX are byte indices.
        emit({0x4c, 0x8b, 0x11, 0x4c, 0x8b, 0x59, 8, 0x31, 0xc0});
        for (unsigned j = 0; j <= 4; ++j)
            regop(0xef, 1, j, j, j);
        if (format == Format::word_squares) {
            emit({0x48, 0x01, 0xd2});
            constant(4, [](unsigned) { return 0x00010001u; });
            constant(5, [&](unsigned) { return uint32_t(p.cells[pair.threshold].value); });
        } else if (format == Format::byte_products)
            constant(5, [](unsigned) { return 0x00010001u; });
        else
            constant(5, [&](unsigned) { return 0x01010101u * uint32_t(p.cells[pair.threshold].value - 1); });
        auto process = [&](unsigned offset, bool tail = false) {
            if (format == Format::word_squares)
                square_words(pair, offset, tail);
            else if (format == Format::byte_products)
                product_bytes(p, offset, tail);
            else
                selected_bytes(pair, offset, tail);
        };
        // At least one full pack is available. The final partial
        // pack ends exactly at the input boundary for every length.
        emit({0x48, 0x81, 0xea});
        word(128);
        auto small = branch(0x82);
        auto top = bytes.size();
        for (unsigned j = 0; j < 4; ++j)
            process(32 * j);
        emit({0x48, 0x05});
        word(128);
        emit({0x48, 0x39, 0xd0});
        resolve(branch(0x86), top);
        if (format != Format::byte_products) {
            regop(0xfe, 1, 0, 0, 1);
            regop(0xfe, 1, 2, 2, 3);
            regop(0xfe, 1, 0, 0, 2);
        }
        here(small);
        emit({0x48, 0x83, 0xc2, 96, 0x48, 0x39, 0xd0});
        auto rest = branch(0x87);
        auto last = bytes.size();
        process(0);
        emit({0x48, 0x83, 0xc0, 32, 0x48, 0x39, 0xd0});
        resolve(branch(0x86), last);
        here(rest);
        emit({0x48, 0x83, 0xe8, 32, 0x48, 0x39, 0xd0});
        auto complete = branch(0x84);
        emit({0x48, 0x89, 0xd0});
        process(0, true);
        here(complete);
        auto done = branch(0);
        here(native);
        return done;
    }
};
} // namespace hap::x64
