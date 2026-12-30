#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace hap::hir {
// The position in each table is a wire operation ID. Changing an entry
// requires a matching semantic revision. Zero means no such operation.
inline constexpr auto primitives = std::to_array<std::string_view>(
    {"+", "-", "×", "÷", "∣", "⌊", "⌈", "⋆", "√", "⍟", "∑", "!", "⊤", "⊥", "=", "≠",
     "<", "≤", ">", "≥", "≡", "≢", "∧", "∨", "⊻", "¬", ",", "⍪", "⍴", "⍳", "⍸", "⊂",
     "⊃", "↑", "↓", "⌽", "⍉", "▽", "⍋", "⍒", "∊", "∪", "∩", "∖", "⍷", "⊆", "⊐", "⊒",
     "⊔", "⊣", "⊢", "⎕", "⍞", "⍕", "⍠", "⍙", "@", "∷", "⍰", "⊩", "↯", "→", "⇝"});
inline constexpr auto modifiers = std::to_array<std::string_view>(
    {"/", "\\", "¨", "⌸", "⍨", "∵", "⌜", "/₂", "⍤", "⍣", "⌺", "∘", "⍥", "⌾", ".", "⟜", "⊸"});
template <size_t N>
constexpr uint8_t opcode(const std::array<std::string_view, N>& table, std::string_view value) {
    static_assert(N < 256);
    const auto it = std::ranges::find(table, value);
    return it == table.end() ? 0 : static_cast<uint8_t>(it - table.begin() + 1);
}
} // namespace hap::hir
