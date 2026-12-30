package app

import (
	"strings"
	"testing"
)

const formatRows = `Pack x ←
    alphabet ← b"abcdefghijklmnop"
    alphabet[16‿16 ⊤ 256 ⊥ ⊥ x]

rows Combine tail ← std.text.FromUtf8 (, Pack⍤1 rows) , tail
Render rows ← std.text.FromUtf8 , Pack⍤1 rows
`

func TestMappedText(t *testing.T) {
	app := source(t, formatRows+`x ← 3‿1 ⍴ 0u8‿15u8‿255u8
⎕ std.io.console.Print Render x
⎕ std.io.console.Print x Combine b""
⎕ std.io.console.Print x Combine std.text.Utf8 "🌊"
⎕ std.io.console.Print x Combine 0u8‿255u8
⎕ std.io.console.Print x Combine 195u8‿169u8‿226u8
⎕ std.io.console.Print Render 1‿2 ⍴ 0u8‿1u8

Arbitrary x ←
    alphabet ← 255u8‿65u8‿66u8‿67u8
    alphabet[4‿4‿4‿4 ⊤ 256 ⊥ ⊥ x]
⎕ std.io.console.Print std.text.FromUtf8 , Arbitrary⍤1 x
`)
	ir := run(t, "explain", app, "--ir")
	if strings.Count(ir, "hp_ascii_rank ") != 2 || strings.Count(ir, "hp_byte_rank ") != 1 {
		t.Fatalf("ASCII proof crossed an unsafe table or missed a safe one\n%s", ir)
	}
	expected := []string{"⟨decoded: aaappp⟩", "⟨decoded: aaappp⟩", "⟨decoded: aaappp🌊⟩", "⟨invalid: 7⟩", "⟨invalid: 8⟩", "⟨decoded: ab⟩", "⟨invalid: 0⟩"}
	for _, opts := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
	compareFaults(t, formatRows+`Try i ←
    i ≡ "0" : Render 2‿2 ⍴ 0u8‿1u8‿255u8‿0u8
    i ≡ "1" : (2‿1 ⍴ b"ab") Combine 1‿2
    i ≡ "2" : (2‿1 ⍴ b"ab") Combine 255u8
    i ≡ "3" : (1‿2 ⍴ b"zz") Combine 255u8
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 4, "")
}
