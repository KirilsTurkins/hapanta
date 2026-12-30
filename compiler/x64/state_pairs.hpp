#pragma once

#include "x64/state_table.hpp"
#include "object/image.hpp"

namespace hap::x64::detail {

// Two to four input bytes can share a lookup if the transition
// depends on a small alphabet. Keep the complete emitted state in this
// equivalence test. Equal successor rows alone would lose scan prefixes.
struct ByteAlphabet {
    ByteRow symbols{};
    std::array<uint8_t, 16> representatives{};
    unsigned count = 0;
};

inline std::optional<ByteAlphabet> alphabet(const StateTable& machine) {
    ByteAlphabet a;
    for (unsigned c = 0; c < 256; ++c) {
        unsigned symbol = 0;
        for (; symbol < a.count; ++symbol) {
            const auto v = a.representatives[symbol];
            if (std::ranges::all_of(machine.transitions,
                                    [&](const ByteRow& row) { return row[c] == row[v]; }))
                break;
        }
        if (symbol == a.count) {
            if (symbol == a.representatives.size())
                return {};
            a.representatives[a.count++] = static_cast<uint8_t>(c);
        }
        a.symbols[c] = static_cast<uint8_t>(symbol);
    }
    return a;
}

struct SymbolBlock {
    unsigned classes = 0, length = 0, shift = 0, first = 0;
    unsigned projection(unsigned i) const {
        return first + 256 * i;
    }
    unsigned transitions() const {
        return projection(length);
    }
    unsigned chunk() const {
        return length == 3 ? 9 : 8;
    }
};

// The high byte of an index is the current row. The low byte contains
// the base-N digits of the input block, with any spare bits used for
// entry alignment. The x64 address scale supplies the remaining bits.
// Scan entries retain every prefix followed by the successor row.
inline SymbolBlock append_blocks(const StateTable& machine, unsigned l1, bool scan, obj::Bytes& table) {
    const auto a = alphabet(machine);
    if (!a || a->count < 2)
        return {};
    const auto budget = std::clamp(l1 / 4, 8192u, 32768u);
    for (unsigned length = 4; length >= 2; --length) {
        const auto n = a->count;
        unsigned entries = 1;
        for (unsigned i = 0; i < length; ++i)
            entries *= n;
        if (entries > 256)
            continue;
        const auto width = scan ? (length == 4 ? 8u : 4u) : 2u;
        unsigned shift = 0;
        while ((256u << shift) < entries * width)
            ++shift;
        const auto stride = 256u << shift;
        // Include all projections, the seed table and the scalar tail.
        const auto overhead = 256 * (sizeof(uint16_t) + length);
        if (table.size() + overhead + stride * machine.transitions.size() > budget)
            continue;
        SymbolBlock plan{n, length, shift, static_cast<unsigned>(table.size())};
        const auto slot = width >> shift;
        for (unsigned scale = entries / n; scale; scale /= n)
            for (auto v : a->symbols)
                table.push_back(static_cast<uint8_t>(v * scale * slot));
        for (unsigned r = 0; r < machine.transitions.size(); ++r) {
            const auto end = table.size() + stride;
            for (unsigned key = 0; key < entries; ++key) {
                unsigned row = r, word = 0, last = 0, offset = 0;
                for (unsigned scale = entries / n; scale; scale /= n) {
                    const auto byte = a->representatives[(key / scale) % n];
                    last = machine.transitions.at(row)[byte];
                    row = machine.rows[last];
                    word |= last << offset;
                    offset += 8;
                }
                if (!scan)
                    obj::put16(table, static_cast<uint16_t>((row << 8) | last));
                else if (length == 4)
                    obj::put64(table, (uint64_t(row) << 32) | word);
                else
                    obj::put32(table, (row << offset) | word);
            }
            table.resize(end);
        }
        return plan;
    }
    return {};
}
} // namespace hap::x64::detail
