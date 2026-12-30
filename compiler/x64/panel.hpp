#pragma once

#include "x64/rows.hpp"

namespace hap::x64 {
// Load the right matrix once per group of rows. Each result keeps the
// original k order. Slots +8, +16, +24 and +32 hold rows remaining, k,
// B base and current A base. Wide kernels use the caller's home area.
// Narrow kernels allocate these slots with their vector save area.
class Panel : public RowTiles {
    unsigned scale() const {
        return fp64 ? 3 : 2;
    }
    static unsigned accumulator(unsigned row, unsigned block, unsigned blocks) {
        const auto i = row * blocks + block;
        return i < 4 ? i : i + 12; // zmm0:3,16:26. zmm4:5 are scratch.
    }
    void narrow_terms(unsigned rows, unsigned blocks, bool first);
    void narrow_bands(unsigned lanes, unsigned rows, unsigned width);

    void wide_terms(unsigned blocks, bool first) {
        for (unsigned j = 0; j < blocks; ++j) {
            memop(0x10, pp(), 27 + j, 0, Memory{10, -1, 0, 64 * j, {}}, j + 1 == blocks ? 0x81u : 0u);
        }
        for (unsigned row = 0; row < 3; ++row) {
            const Memory item{1, row ? 2 : -1, row == 2 ? 1u : 0u, 0, {}};
            prefix(1, 0, &item, 2);
            byte(fp64 ? 0x19 : 0x18);
            modrm(4, item);
            for (unsigned j = 0; j < blocks; ++j) {
                const auto dst = accumulator(row, j, blocks);
                const unsigned product = first ? dst : 5;
                if (dword) {
                    prefix(1, 4, nullptr, 2, false, product, 27 + j);
                    byte(0x40); // vpmulld
                    byte(0xc0 | ((product & 7) << 3) | ((27 + j) & 7));
                } else
                    regop(0x59, pp(), product, 4, 27 + j);
                if (!first)
                    accumulate(dst, 5);
            }
        }
    }
    void terms(unsigned rows, unsigned blocks, bool first) {
        if (evex)
            wide_terms(blocks, first);
        else
            narrow_terms(rows, blocks, first);
        emit({0x48, 0x83, 0xc1});
        byte(size()); // advance A over k
        emit({0x4f, 0x8d, 0x14});
        byte((scale() << 6) | 0x0a); // B += n
        emit({0x49, 0xff, 0xcb});    // --remaining k
    }
    void block(unsigned columns, unsigned rows = 3) {
        emit({0x4c, 0x8b, 0x54, 0x24, 0x18}); // r10 = B
        emit({0x4d, 0x8d, 0x14});
        byte((scale() << 6) | 0x02);          // r10 += column
        emit({0x48, 0x8b, 0x4c, 0x24, 0x20}); // restore A
        emit({0x4c, 0x8b, 0x5c, 0x24, 0x10}); // r11 = k
        terms(rows, columns, true);
        auto done = branch(0x84);
        const auto inner = bytes.size();
        terms(rows, columns, false);
        resolve(branch(0x85), inner);
        here(done);
        emit({0x4d, 0x89, 0xc3}); // r11 = C
        const auto stride = evex ? 64u : vex ? 32u : 16u;
        for (unsigned i = 0; i < rows; ++i) {
            for (unsigned j = 0; j < columns; ++j) {
                const auto reg = evex ? accumulator(i, j, columns) : i * columns + j;
                memop(0x11, pp(), reg, 0, mem(11, j * stride), evex && j + 1 == columns ? 1u : 0u);
            }
            emit({0x4f, 0x8d, 0x1c});
            byte((scale() << 6) | 0x0b); // C += n
        }
    }
    void available(unsigned step) {
        emit({0x4d, 0x89, 0xca, 0x49, 0x29, 0xc2, 0x49, 0x83, 0xfa});
        byte(step);
    }
    void bands() {
        // At most five packs fit in the volatile register bank. Reuse
        // their body for the last band by masking just the final pack.
        const auto lanes = 64 / size();
        available(5 * lanes);
        const auto small = branch(0x82);
        byte(0xb9);
        word(lanes);
        low_mask();
        const auto head = bytes.size();
        block(5);
        add_index(5 * lanes);
        emit({0x4c, 0x39, 0xc8}); // column >= n, including a partial pack
        const auto done = branch(0x83);
        available(5 * lanes);
        resolve(branch(0x83), head);
        here(small);
        // K1 covers 1..lanes cells of the last pack. Earlier loads
        // and stores are full width even in this final band.
        emit({0x44, 0x89, 0xd1, 0xff, 0xc9, 0x83, 0xe1});
        byte(lanes - 1);
        emit({0xff, 0xc1});
        low_mask();
        emit({0x49, 0x83, 0xfa});
        byte(4 * lanes);
        resolve(branch(0x87), head);
        std::vector<size_t> exits;
        for (unsigned width = 4; width > 1; --width) {
            emit({0x49, 0x83, 0xfa});
            byte((width - 1) * lanes);
            const auto smaller = branch(0x86);
            block(width);
            exits.push_back(branch(0));
            here(smaller);
        }
        block(1);
        for (auto exit : exits)
            here(exit);
        here(done);
    }

  protected:
    bool dword = false;
    explicit Panel(obj::Image& os) : RowTiles(os) {}
    void accumulate(unsigned dst, unsigned x) {
        if (dword)
            regop(0xfe, 1, dst, dst, x); // vpaddd
        else
            regop(0x58, pp(), dst, dst, x);
    }
    void narrow_rows(const std::string& label, unsigned lanes);
    size_t panel_rows() {
        emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x03});
        const auto small = branch(0x82);
        emit({0x48, 0x83, 0x7c, 0x24, 0x10, 0x00});
        const auto empty = branch(0x84);
        emit({0x48, 0x89, 0x54, 0x24, 0x18, 0x48, 0x8b, 0x54, 0x24, 0x10});
        emit({0x48, 0xc1, 0xe2});
        byte(scale()); // rdx = byte stride of A
        const auto next = bytes.size();
        emit({0x48, 0x89, 0x4c, 0x24, 0x20, 0x31, 0xc0});
        bands();
        emit({0x4d, 0x89, 0xd8}); // C at end of last block
        emit({0x48, 0x8b, 0x4c, 0x24, 0x20, 0x48, 0x8d, 0x0c, 0x51, 0x48, 0x01, 0xd1}); // A += 3*stride
        emit({0x48, 0x83, 0x6c, 0x24, 0x08, 0x03});
        const auto done = branch(0x84);
        emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x03});
        resolve(branch(0x83), next);
        emit({0x48, 0x8b, 0x54, 0x24, 0x18}); // restore B for one or two rows
        here(empty);
        here(small);
        return done;
    }
};
} // namespace hap::x64
