package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestTextMaps(t *testing.T) {
	var values []string
	var pieces []string
	for i := 0; i < 256; i++ {
		switch {
		case i == 0:
			pieces = append(pieces, "")
		case i == 1:
			pieces = append(pieces, "λ🍃")
		case i >= 128:
			pieces = append(pieces, "high")
		case i >= 48 && i <= 57:
			pieces = append(pieces, "**")
		default:
			pieces = append(pieces, string(rune(i)))
		}
	}
	for _, v := range []byte(strings.Join(pieces, "/")) {
		values = append(values, fmt.Sprintf("%du8", v))
	}
	src := `Map c ←
    c = 0u8 : ""
    c = 1u8 : "λ🍃"
    c ≥ 128u8 : "high"
    (c ≥ 48u8) ∧ c ≤ 57u8 : "**"
    text ⊥ [c]
v ← (u8 ⍕ ⍳ 256).packed
words ← Map¨ v
joined ← "/" std.text.Join Map¨ v
⎕ std.io.console.Print (⊤ joined) ≡ ` + strings.Join(values, "‿") + `
⎕ std.io.console.Print joined ≡ "/" std.text.Join words
⎕ std.io.console.Print (words[0] ≡ "") ∧ words[255] ≡ "high"
⎕ std.io.console.Print ("" std.text.Join Map¨ 1u8‿0u8‿53u8) ≡ "λ🍃**"
⎕ std.io.console.Print ("," std.text.Join ⍕¨ ¯1‿0‿9999999999999999999999999) ≡ "-1,0,9999999999999999999999999"
⎕ std.io.console.Print ("-" std.text.Join ⍕¨ 1u64‿18446744073709551615u64) ≡ "1-18446744073709551615"
⎕ std.io.console.Print ("/" std.text.Join ⍕¨ ¯128i8‿127i8) ≡ "-128/127"
⎕ std.io.console.Print ("|" std.text.Join ⍕¨ true‿false) ≡ "true|false"
⎕ std.io.console.Print (";" std.text.Join ["a" ⋄ "b"]) ≡ "a;b"
⎕ std.io.console.Print (";" std.text.Join []) ≡ ""
`
	plan := verifyCells(t, src, 10)
	requireText(t, plan, "hp_each_text", "hp_join_byte_text", "hp_join_shown", "hp_text_join")

	compareFaults(t, `Letters b ← text ⊥ [b]
Pick "0" ← "" std.text.Join Letters¨ [128u8]
Pick "1" ← "," std.text.Join Letters¨ 0u8‿65u8‿240u8‿128u8
Pick "2" ← Letters¨ 1u8‿2u8‿255u8
Pick "3" ← "" std.text.Join Letters¨ 195u8‿164u8
⎕ Main env ⇐
    result ← ⎕ std.io.console.Print Pick env.argv[0]
    0
`, 4, "invalid UTF-8")
}
