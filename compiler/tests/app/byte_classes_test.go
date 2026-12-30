package app

import (
	"encoding/hex"
	"math/rand"
	"strings"
	"testing"
)

// Retain position types through indexing. The reference filters bytes
// one at a time, independently of the compiler's Boolean truth table.
func testByteClasses(t *testing.T) {
	const program = `Pair xs ← u32 ⍸ (xs = 8u8) ∨ 10u8 = xs
Wrap xs ← ⍸ (xs ≥ 236u8) ∨ 12u8 > xs
Digits xs ← u32 ⍸ (48u8 ≤ xs) ∧ xs < 58u8
Letters xs ← ⍸ ((xs ≥ 65u8) ∧ xs ≤ 90u8) ∨ ((xs ≥ 97u8) ∧ xs ≤ 122u8)
AnyBlank xs ← ∨/ (xs = 32u8) ∨ xs = 0u8
Visible xs ← ∧/ (xs ≥ 32u8) ∧ 127u8 > xs
Scattered xs ← ⍸ (xs = 8u8) ∨ xs = 11u8
SetDigits xs ← ⍸ xs ∊ b"5680127394"
Upper xs ← u32 ⍸ (xs ∊ b"ABCDEFGHIJKLMNOPQRSTUVWXYZ") ∨ xs = 91u8
Bit true ← "1"
Bit false ← "0"
Evaluate line ←
    raw ← 1 ↓ (std.bytes.Unhex line).bytes
    p ← std.bytes.Hex raw[Pair raw]
    q ← std.bytes.Hex raw[Wrap raw]
    r ← std.bytes.Hex raw[Digits raw]
    s ← std.bytes.Hex raw[Letters raw]
    t ← std.bytes.Hex raw[Scattered raw]
    u ← std.bytes.Hex raw[SetDigits raw]
    v ← std.bytes.Hex raw[Upper raw]
    p , "/" , q , "/" , r , "/" , s , "/" , t , "/" , u , "/" , v , "/" , (Bit AnyBlank raw) , Bit Visible raw
`
	var inputs, want []string
	add := func(data []byte) {
		inputs = append(inputs, "ff"+hex.EncodeToString(data))
		var fields []string
		for _, include := range []func(byte) bool{
			func(b byte) bool { return b == 8 || b == 10 },
			func(b byte) bool { return b >= 236 || b < 12 },
			func(b byte) bool { return b >= '0' && b <= '9' },
			func(b byte) bool { return b >= 'A' && b <= 'Z' || b >= 'a' && b <= 'z' },
			func(b byte) bool { return b == 8 || b == 11 },
			func(b byte) bool { return b >= '0' && b <= '9' },
			func(b byte) bool { return b >= 'A' && b <= '[' },
		} {
			var kept []byte
			for _, b := range data {
				if include(b) {
					kept = append(kept, b)
				}
			}
			fields = append(fields, hex.EncodeToString(kept))
		}
		anyBlank, visible := "0", "1"
		for _, b := range data {
			if b == 32 || b == 0 {
				anyBlank = "1"
			}
			if b < 32 || b > 126 {
				visible = "0"
			}
		}
		fields = append(fields, anyBlank+visible)
		want = append(want, strings.Join(fields, "/"))
	}
	for c := 0; c < 256; c++ {
		data := make([]byte, 64)
		for i := range data {
			data[i] = byte(c + 37*i)
		}
		add(data)
	}
	rng := rand.New(rand.NewSource(17231))
	for _, n := range []int{0, 1, 2, 7, 8, 15, 16, 17, 25, 31, 32, 33, 45, 47, 48, 49, 61, 62, 63, 64, 65, 66, 79, 80, 95, 96, 97, 128, 129, 257} {
		for _, pattern := range []string{"", "abcXYZ", "012", "\x08\x0a", "\x00 \xff"} {
			data := make([]byte, n)
			if pattern == "" {
				_, _ = rng.Read(data)
			} else {
				for i := range data {
					data[i] = pattern[i%len(pattern)]
				}
			}
			add(data)
		}
	}
	ir := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Pair", "Scattered", "Wrap", "Digits", "Letters", "AnyBlank", "Visible", "SetDigits", "Upper"} {
		requireText(t, ir, name+"  fused byte classes=1")
	}
	requireText(t, ir, "byte bitmap  64-bit byte masks")
	t.Logf("verified %d input blocks", len(inputs))
}

// Named predicates must retain the lexical rule and the full selector
// on a miss. Test both outcomes of each reduction at vector boundaries.
func testMappedStreams(t *testing.T) {
	const program = `Outside x∷u8 ← (x < 48u8) ∨ x > 57u8
Inside x∷u8 ← ¬ Outside x
Digit ← Inside
Also x∷u8 ← (x ≥ 48u8) ∧ x ≤ 57u8
Either x∷text ← true
Either x∷u8 ← Inside x
AllDigits xs ← ∧/ Inside xs
Invalid xs ← ∨/ Outside xs
Chosen xs ← u32 ⍸ Digit xs
Inverted xs ← ⍸ ¬ Also xs
Shared xs ←
    m ← Outside xs
    (∨/ m) ∨ ∧/ m
Overloaded xs ← ∨/ Either xs
Bit true ← "1"
Bit false ← "0"
Evaluate line ←
    raw ← 1 ↓ (std.bytes.Unhex line).bytes
    a ← std.bytes.Hex raw[Chosen raw]
    b ← std.bytes.Hex raw[Inverted raw]
    a , "/" , b , "/" , (Bit AllDigits raw) , (Bit Invalid raw) , (Bit Shared raw) , Bit Overloaded raw
`
	var inputs, want []string
	bit := func(b bool) string {
		if b {
			return "1"
		}
		return "0"
	}
	add := func(data []byte) {
		inputs = append(inputs, "ff"+hex.EncodeToString(data))
		var digits, other []byte
		for _, x := range data {
			if x >= '0' && x <= '9' {
				digits = append(digits, x)
			} else {
				other = append(other, x)
			}
		}
		want = append(want, hex.EncodeToString(digits)+"/"+hex.EncodeToString(other)+"/"+
			bit(len(other) == 0)+bit(len(other) > 0)+bit(len(other) > 0 || len(digits) == 0)+bit(len(digits) > 0))
	}
	for i := 0; i < 256; i++ {
		add([]byte{byte(i)})
	}
	for _, size := range []int{0, 1, 7, 8, 15, 16, 17, 31, 32, 33, 47, 48, 49, 63, 64, 65, 127, 128, 129, 257} {
		block := []byte(strings.Repeat("3", size))
		add(block)
		for _, at := range []int{0, size / 2, size - 1} {
			if size != 0 {
				block[at] = 255
				add(block)
				block[at] = '0'
			}
		}
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"AllDigits", "Invalid", "Chosen", "Inverted"} {
		requireText(t, plan, name+"  fused byte predicates=1")
	}
	for _, name := range []string{"Shared", "Overloaded"} {
		excludeText(t, plan, name+"  fused byte predicates=")
	}
	t.Logf("verified %d predicate inputs", len(inputs))
}

func testMappedText(t *testing.T) {
	// All byte values can reach Clean. CaseFold may preserve a valid
	// input encoding, but it cannot certify an arbitrary octet stream.
	const program = `Clean c∷u8 ←
    c < 128u8 : c
    63u8
CaseFold c∷u8 ←
    (c ≥ 65u8) ∧ c ≤ 90u8 : c + 32u8
    c
Scrub xs ← text ⊥ Clean xs
Fold xs ← text ⊥ CaseFold xs
FoldText s ← text ⊥ CaseFold ⊤ s
Shared xs ←
    mapped ← Clean xs
    (text ⊥ mapped) ≡ text ⊥ ⌽ ⌽ mapped
Check true ← "1"
Check false ← "0"
Evaluate line ←
    raw ← 1 ↓ (std.bytes.Unhex line).bytes
    clean ← Scrub raw
    sample ← clean , "ΩŻÄÉ𐐒Z"
    a ← std.bytes.Hex ⊤ clean
    b ← std.bytes.Hex ⊤ Fold ⊤ sample
    c ← std.bytes.Hex ⊤ FoldText sample
    a , "/" , b , "/" , c , "/" , Check Shared raw
`
	var inputs, want []string
	add := func(raw []byte) {
		inputs = append(inputs, "ff"+hex.EncodeToString(raw))
		clean := append([]byte(nil), raw...)
		for i, c := range clean {
			if c >= 128 {
				clean[i] = '?'
			}
		}
		folded := append(append([]byte(nil), clean...), []byte("ΩŻÄÉ𐐒Z")...)
		for i, c := range folded {
			if 'A' <= c && c <= 'Z' {
				folded[i] = c + 32
			}
		}
		result := hex.EncodeToString(folded)
		want = append(want, hex.EncodeToString(clean)+"/"+result+"/"+result+"/1")
	}
	for i := range 256 {
		add([]byte{byte(i)})
	}
	rng := rand.New(rand.NewSource(1457))
	for _, n := range []int{2, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 257, 1027} {
		data := make([]byte, n)
		_, _ = rng.Read(data)
		add(data)
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Scrub", "FoldText"} {
		requireText(t, plan, name+"  byte maps into text=1", name+"  proved UTF-8 outputs=1")
	}
	requireText(t, plan, "Fold  byte maps into text=1")
	excludeText(t, plan, "Fold  proved UTF-8 outputs=", "Shared  byte maps into text=")
	// The map can also break valid input. Keep the decoding fault at
	// the original expression and never replay a write on that path.
	compareFaults(t, `Bad c∷u8 ←
    c = 48u8 : 255u8
    192u8
Broken s ← text ⊥ Bad ⊤ s
⎕ Run word ←
    _ ← ⎕ std.io.console.Print "entered"
    Broken word
⎕ Main env ⇐
    reply ← ⎕ Run env.argv[0]
    ⎕ std.io.console.Print reply
`, 2, "program.hap")
	// A guarded cell rule on an empty vector still needs its ordinary
	// prototype evaluation. Verify the diagnostic in both modes.
	compareFaults(t, `Guarded c∷u8 ←
    c < 128u8 : c
    63u8
Scrub xs ← text ⊥ Guarded xs
⎕ Main env ⇐
    ⎕ std.io.console.Print Scrub 0 ↑ ⊤ env.argv[0]
`, 1, "program.hap")
	t.Logf("verified %d mapped text inputs", len(inputs))
}
