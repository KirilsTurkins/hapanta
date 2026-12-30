#pragma once
#include <string_view>

namespace hap::names {
inline constexpr std::u32string_view glyphs = U"+-×÷∣⌊⌈⋆√⍟∑!⊤⊥=≠<≤>≥≡≢∧∨⊻¬∵,⍪⍴⍳⍸⊂⊃↑↓⌽⍉▽⍋⍒∊∪∩∖⍷⊆⍙⊐⊒⊔"
                                              U"/\\₂⌜⌺⌸¨⍤∘⊸⟜⍨⍥⍣⌾⊣⊢⍺⍵▦⎕⍞⍕⍠∷⍰⊩→⇝←⇐↞↯⊨…·_‿⋄@:.()[]{}⟨⟩⟦⟧";
inline bool digit(char32_t cp) {
    return cp >= '0' && cp <= '9';
}
inline bool letter(char32_t cp) {
    if (glyphs.find(cp) != glyphs.npos || cp == U'¯' || cp == U'⍝')
        return false;
    return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= 0xc0 && cp <= 0x2af) ||
           (cp >= 0x370 && cp <= 0x1fff) || cp == U'∆' || cp == U'ℤ' || cp == U'ℚ' ||
           (cp >= 0x3040 && cp <= 0xd7af) || (cp >= 0xf900 && cp <= 0xfaff) ||
           (cp >= 0x20000 && cp <= 0x3134f);
}
// A computed member denotes a single field, never a dotted path.
// Whitespace and punctuation other than the separator are allowed.
inline constexpr bool field(std::string_view key) {
    return !key.empty() && key.find('.') == key.npos && key.find('\0') == key.npos;
}
} // namespace hap::names
