#include "x64/panel.hpp"

namespace hap::x64 {
// Three rows by three packs, or two rows by four packs. Accumulators
// occupy 0..8, row factors 9..11, the right pack 12 and a product 13.
// Consume the right pack in place for the last row of an update.
void Panel::narrow_terms(unsigned rows, unsigned blocks, bool first) {
    constexpr unsigned factor = 9, right = 12, temp = 13;
    for (unsigned r = 0; r < rows; ++r)
        replicate(factor + r, Memory{1, r ? 2 : -1, r == 2 ? 1u : 0u, 0, {}});
    for (unsigned j = 0; j < blocks; ++j) {
        load(right, Memory{10, -1, 0, j * (vex ? 32u : 16u), {}});
        for (unsigned r = 0; r < rows; ++r) {
            const unsigned acc = r * blocks + j;
            const unsigned dst = first ? acc : r + 1 == rows ? right : temp;
            if (dword) {
                prefix(1, factor + r, nullptr, 2, false, dst, right);
                byte(0x40); // vpmulld after the whole-product range proof
                byte(0xc0 | ((dst & 7) << 3) | (right & 7));
            } else if (vex)
                regop(0x59, pp(), dst, factor + r, right);
            else {
                copy(dst, right);
                regop(0x59, pp(), dst, dst, factor + r);
            }
            if (!first)
                accumulate(acc, dst);
        }
    }
}

void Panel::narrow_bands(unsigned lanes, unsigned rows, unsigned width) {
    available(width * lanes);
    const auto tail = branch(0x82);
    const auto head = bytes.size();
    block(width, rows);
    add_index(width * lanes);
    available(width * lanes);
    resolve(branch(0x83), head);
    here(tail);
    // R10 holds the remaining columns. At most one shorter group
    // of whole packs is needed before a partial final pack.
    std::vector<size_t> partial;
    for (unsigned w = width - 1; w > 1; --w) {
        emit({0x49, 0x83, 0xfa});
        byte(w * lanes);
        const auto smaller = branch(0x82);
        block(w, rows);
        add_index(w * lanes);
        partial.push_back(branch(0));
        here(smaller);
    }
    emit({0x49, 0x83, 0xfa});
    byte(lanes);
    partial.push_back(branch(0x82));
    const auto one = bytes.size();
    block(1, rows);
    add_index(lanes);
    for (auto jump : partial)
        here(jump);

    // All rows have at least one full pack. A short tail can use the
    // same loop at n-lanes and repeat a few identical output cells.
    emit({0x4c, 0x39, 0xc8});
    const auto done = branch(0x84);
    emit({0x49, 0x8d, 0x41});
    byte(256 - lanes);
    resolve(branch(0), one);
    here(done);
}

void Panel::narrow_rows(const std::string& label, unsigned lanes) {
    const auto begin = start(label);
    // The branch from the matrix entry arrives with the original stack,
    // R10=m>=2, R11=k>0, R9=n>=lanes. Reserve four working slots, then
    // save XMM6..13 at aligned offsets from RSP.
    scalar = wide = evex = false;
    std::array<obj::RegisterSave, 8> saves{};
    constexpr unsigned frame = 184;
    adjust(frame, true);
    const auto allocation = static_cast<uint8_t>(bytes.size() - begin);
    for (unsigned i = 0; i < saves.size(); ++i) {
        const auto offset = 48 + 16 * i;
        memop(0x29, 0, 6 + i, 0, Memory::stack(offset));
        saves[i] = {6 + i, obj::checked(bytes.size() - begin), offset};
    }
    wide = vex;
    emit({0x4c, 0x89, 0x54, 0x24, 0x08, 0x4c, 0x89, 0x5c, 0x24, 0x10}); // rows and k
    emit({0x48, 0x89, 0x54, 0x24, 0x18, 0x4c, 0x89, 0xda});             // B base, rdx=k
    emit({0x48, 0xc1, 0xe2});
    byte(scale()); // byte stride of A
    const auto next = bytes.size();
    emit({0x48, 0x89, 0x4c, 0x24, 0x20, 0x31, 0xc0}); // A base, column=0

    // Cover the height with threes and twos. Leave two pairs for four
    // remaining rows. A row just over three packs also fits a single
    // two-row group, saving a second traversal of the contracted axis.
    emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x03});
    const auto three = branch(0x84);
    const auto two = branch(0x82);
    emit({0x48, 0x83, 0x7c, 0x24, 0x08, 0x04});
    const auto four = branch(0x84);
    compare(lanes * 3);
    const auto short_row = branch(0x86);
    compare(lanes * 4);
    const auto four_packs = branch(0x86);
    here(three);
    here(short_row);
    narrow_bands(lanes, 3, 3);
    emit({0x48, 0x83, 0x6c, 0x24, 0x08, 0x01}); // consume extra row
    emit({0x48, 0x01, 0x54, 0x24, 0x20});       // advance A by one
    const auto advance = branch(0);
    here(four_packs);
    here(two);
    here(four);
    narrow_bands(lanes, 2, 4);
    here(advance);
    emit({0x4d, 0x89, 0xd8});                                     // C at end of group
    emit({0x48, 0x8b, 0x4c, 0x24, 0x20, 0x48, 0x8d, 0x0c, 0x51}); // advance A by two
    emit({0x48, 0x83, 0x6c, 0x24, 0x08, 0x02});
    resolve(branch(0x85), next);
    wide = false;
    for (const auto& save : saves)
        memop(0x28, 0, save.reg, 0, Memory::stack(save.offset));
    clear_high();
    adjust(frame, false);
    byte(0xc3);
    finish();
    image.frame(label, bytes.size() - begin, allocation, frame, saves);
}
} // namespace hap::x64
