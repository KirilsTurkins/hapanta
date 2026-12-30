#include "x64/state_pairs.hpp"

#include <bit>
#include <stdexcept>

namespace {
using namespace hap;
using x64::detail::StateTable;
void check(bool valid) {
    if (!valid)
        throw std::runtime_error("incorrect byte transition block");
}

// A state byte and the row it selects are generally different. The high
// bit participates in both, even for an alphabet of just two symbols.
StateTable machine(unsigned rows, unsigned symbols) {
    StateTable t;
    t.transitions.resize(rows);
    for (unsigned i = 0; i < 256; ++i) {
        t.rows[i] = static_cast<uint8_t>((i * 29 + 7) % rows);
        for (unsigned r = 0; r < rows; ++r)
            t.transitions[r][i] = static_cast<uint8_t>(131 + r * 19 + (i % symbols) * 61);
    }
    return t;
}

// Size the packed rows independently. All rows have the same power-of-two
// stride, so unused entries count against the budget too.
unsigned longest(unsigned rows, unsigned n, bool scan, unsigned budget) {
    unsigned best = 0;
    for (unsigned size = 2, cells = n * n; cells <= 256 && size <= 4; ++size, cells *= n) {
        const auto width = scan ? std::bit_ceil(size + 1) : 2u;
        const auto stride = std::max(256u, std::bit_ceil(cells * width));
        if (512 + 256 * size + rows * (512 + stride) <= budget)
            best = size;
    }
    return best;
}

void inspect(const StateTable& t, unsigned n, bool scan, unsigned l1) {
    const auto budget = std::clamp(l1 / 4, 8192u, 32768u);
    const auto rows = static_cast<unsigned>(t.transitions.size());
    obj::Bytes bytes(rows * 512);
    const auto block = x64::detail::append_blocks(t, l1, scan, bytes);
    check(block.length == longest(rows, n, scan, budget));
    if (!block.length) {
        check(!block.classes && bytes.size() == rows * 512);
        return;
    }
    check(block.classes == n && bytes.size() + 512 <= budget && block.shift <= 3);
    check(block.chunk() % block.length == 0);
    unsigned count = 1;
    for (unsigned i = 0; i < block.length; ++i)
        count *= n;
    for (unsigned key = 0; key < count; ++key) {
        // Decode the input little-endian and use representatives near
        // the end of the byte range, independently of the compiler.
        std::array<unsigned, 4> input;
        unsigned index = 0, digits = key;
        for (unsigned i = 0; i < block.length; ++i) {
            input[i] = 255 - ((255 - digits % n) % n);
            digits /= n;
            index += bytes.at(block.projection(i) + input[i]);
        }
        check(index < 256);
        for (unsigned r = 0; r < rows; ++r) {
            unsigned next = r, last = 0;
            auto off = block.transitions() + (((r << 8) | index) << block.shift);
            for (unsigned i = 0; i < block.length; ++i) {
                last = t.transitions.at(next).at(input[i]);
                next = t.rows.at(last);
                if (scan)
                    check(bytes.at(off++) == last);
            }
            if (!scan)
                check(bytes.at(off++) == last);
            check(bytes.at(off) == next);
        }
    }
}
} // namespace

void transition_blocks() {
    for (unsigned rows : {1u, 2u, 3u, 4u, 5u, 6u, 8u, 9u, 10u, 13u, 16u, 24u, 32u, 64u})
        for (unsigned n = 2; n <= 17; ++n) {
            const auto t = machine(rows, n);
            for (auto l1 : {0u, 32768u, 49152u, 131072u, 262144u})
                for (bool scan : {false, true})
                    inspect(t, n, scan, l1);
        }
}
