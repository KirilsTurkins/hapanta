package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Inspect each result as a sequence, including both halves of a mask,
// exact positions, a separate payload and UTF-8 checked after selection.
func testByteCompaction(t *testing.T) {
	const program = `Compound x ← x[(x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8]
Plain x ← x[x ≥ 160u8]
Mapped x ← x[⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8]
Typed x ← x[u32 ⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8]
x Extra values ← values[(x = 0u8) ∨ (x ≥ 240u8) ∨ 17u8 = x]
Letters x ← text ⊥ x[(x ≥ 65u8) ∧ x ≤ 90u8]
Ascii x ← text ⊥ x[x < 128u8]
Hits x ← ≢ ⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8
Packed x ← ≢ u32 ⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8
Parity x ←
    0 = ≢ x : false
    ⊻/ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8
Bit false ← "0"
Bit true ← "1"
Evaluate line ←
    x ← 1 ↓ (std.bytes.Unhex line).bytes
    a ← std.bytes.Hex Compound x
    b ← std.bytes.Hex Plain x
    c ← std.bytes.Hex Mapped x
    d ← std.bytes.Hex Typed x
    e ← std.bytes.Hex x Extra (⌽ x)
    f ← std.bytes.Hex ⊤ Letters x
    g ← std.bytes.Hex ⊤ Ascii x
    (Hits x) ≢ (Packed x) : ↯ "position count"
    (Hits x) ≢ (≢ Compound x) : ↯ "selected count"
    a , "/" , b , "/" , c , "/" , d , "/" , e , "/" , f , "/" , g , "/" , Bit Parity x
`
	var cases, want []string
	add := func(values []byte) {
		cases = append(cases, "d0"+hex.EncodeToString(values))
		var selected, plain, extra, letters, ascii []byte
		for i, x := range values {
			if strings.IndexByte("-/x:", x) >= 0 || x > 192 || x == 33 {
				selected = append(selected, x)
			}
			if x >= 160 {
				plain = append(plain, x)
			}
			if x == 0 || x >= 240 || x == 17 {
				extra = append(extra, values[len(values)-i-1])
			}
			if x >= 'A' && x <= 'Z' {
				letters = append(letters, x)
			}
			if x < 128 {
				ascii = append(ascii, x)
			}
		}
		want = append(want, fmt.Sprintf("%x/%x/%x/%x/%x/%x/%x/%d", selected, plain, selected, selected, extra, letters, ascii, len(selected)%2))
	}
	for n := 0; n < 83; n++ {
		block := make([]byte, n)
		for i := range block {
			block[i] = byte(i*191 + 13*n)
		}
		add(block)
	}
	for _, n := range []int{63, 64, 65, 127, 128, 129, 130, 191, 192, 193, 255, 256, 257, 511, 512, 513, 1025, 4097} {
		for _, pattern := range []string{"", "x", "y", "!\xff\x00\x11aZ"} {
			block := make([]byte, n)
			for i := range block {
				if pattern == "" {
					block[i] = byte(i*71 + 61*n)
				} else {
					block[i] = pattern[i%len(pattern)]
				}
			}
			add(block)
		}
	}
	plan := checkLineModes(t, tool(t), program, cases, want, cpuModes)
	for _, name := range []string{"Plain", "Compound", "Mapped", "Typed", "Extra", "Letters", "Ascii"} {
		requireText(t, plan, name+"  direct byte selections=1")
	}
	for _, name := range []string{"Hits", "Packed"} {
		requireText(t, plan, name+"  direct byte counts=1")
	}
	requireText(t, plan, "Parity  fused byte classes=1")
	t.Logf("verified %d compacted blocks in %d modes", len(cases), len(cpuModes))

	// Count and payload must agree after publication. A second reader
	// keeps the original positions and a narrower type keeps its checks.
	shared := verifyCells(t, `Reused x ←
    p ← u32 ⍸ (x ≥ 65u8) ∧ x ≤ 90u8
    ⟨positions: p, selected: x[p]⟩
Present x ← ≢ u8 ⍸ (x ≥ 65u8) ∧ x ≤ 90u8
Large x ←
    p ← u32 ⍸ (x = 0u8) ∨ x ≥ 32u8
    ⟨last: p[(≢ p) - 1], count: ≢ p⟩
Shared x ←
    mask ← (x ≥ 65u8) ∧ x ≤ 90u8
    ⟨count: ≢ ⍸ mask, mask: mask, bytes: x[mask]⟩
a ← Reused b"aZ7A"
b ← Shared b"BYo!"
⎕ std.io.console.Print a.positions ≡ 1u32‿3u32
⎕ std.io.console.Print a.selected ≡ b"ZA"
⎕ std.io.console.Print 2 ≡ Present b"ABc"
⎕ std.io.console.Print b.count ≡ 2
⎕ std.io.console.Print b.mask ≡ true‿true‿false‿false
⎕ std.io.console.Print b.bytes ≡ b"BY"
⎕ std.io.console.Print (Large [5000] ▽ [78u8]) ≡ ⟨last: 4999u32, count: 5000⟩
⎕ std.io.console.Print (Large [35000] ▽ [78u8]) ≡ ⟨last: 34999u32, count: 35000⟩
`, 8)
	excludeText(t, shared, "Reused  direct byte selections=", "Present  direct byte counts=", "Shared  direct byte selections=")

	compareFaults(t, `Bad x ← text ⊥ x[(x = 195u8) ∨ x = 65u8]
Wrong x ←
    row ← b"ab"
    row[(x < 7u8) ∨ x ≥ 122u8]
BadIndex x ←
    row ← b"x"
    row[u32 ⍸ (x > 7u8) ∨ x = 0u8]
Run mode ←
    mode ≡ "0" : Bad ⊤ "Aé"
    mode ≡ "1" : Wrong b"xyz"
    BadIndex b"ax"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Run env.argv[0]
`, 3, "program.hap")

	compareFaults(t, `Overflow x ← ≢ u8 ⍸ (x ≥ 120u8) ∧ x ≤ 127u8
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Overflow [257] ▽ [120u8]
`, 1, "position 256")
}
