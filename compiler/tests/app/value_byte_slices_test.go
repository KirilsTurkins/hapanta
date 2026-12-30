package app

import (
	"encoding/hex"
	"strings"
	"testing"
)

func testByteWindows(t *testing.T) {
	// Enumerate all valid cuts of mixed one- to four-byte scalars. Keep
	// raw and already valid inputs separate, including empty interior
	// windows and malformed bytes immediately outside the decoded span.
	const program = `n Head word ← text ⊥ n ↑ ⊤ word
n Tail word ← text ⊥ n ↓ ⊤ word
where Extract word ←
    first ← where.a
    last ← where.b
    text ⊥ (⊤ word)[first … last]
where Decode raw ←
    first ← where.a
    last ← where.b
    text ⊥ raw[first … last]
where Bytes raw ←
    first ← where.a
    last ← where.b
    raw[first … last]
Round word ← text ⊥ ⊤ word
Trim word ← text ⊥ 1 ↓ ¯1 ↓ ⊤ word
Strip raw ← text ⊥ 1 ↓ ¯1 ↓ raw
Shared word ←
    data ← ⊤ word
    part ← text ⊥ 1 ↓ ¯1 ↓ data
    (≢ data) = 2 + ≢ ⊤ part
Hex word ← std.bytes.Hex ⊤ word
Evaluate line ←
    input ← (std.bytes.Unhex line).bytes
    a ← ⊥ input[0]
    b ← ⊥ input[1]
    raw ← 2 ↓ input
    word ← text ⊥ raw
    where ← ⟨a: a, b: b⟩
    first ← Hex where Extract word
    next ← Hex where Decode raw
    view ← std.bytes.Hex where Bytes raw
    head ← Hex a Head word
    tail ← Hex b Tail word
    other ← Hex (b - ≢ raw) Head word
    copy ← Hex Round word
    frame ← "[" , word , "]"
    ¬ Shared frame : ↯ "lost observer"
    cut ← Hex Trim frame
    plain ← Hex Strip (([255u8] , raw) , [254u8])
    first , "/" , next , "/" , view , "/" , head , "/" , tail , "/" , other , "/" , copy , "/" , cut , "/" , plain
`
	var inputs, want []string
	for _, word := range []string{"", "a", "μ", "a\x00é中🌊z", strings.Repeat("ø🤔x", 12), strings.Repeat("A", 31) + "π" + strings.Repeat("界", 12)} {
		octets := []byte(word)
		var cuts []int
		for i := range word {
			if len(word) < 30 || i < 4 || i >= 27 && i <= 36 || i >= len(word)-9 {
				cuts = append(cuts, i)
			}
		}
		cuts = append(cuts, len(word))
		for _, a := range cuts {
			for _, b := range cuts {
				if a > b {
					continue
				}
				inputs = append(inputs, hex.EncodeToString(append([]byte{byte(a), byte(b)}, octets...)))
				encode := hex.EncodeToString
				window := encode(octets[a:b])
				right := encode(octets[b:])
				full := encode(octets)
				want = append(want, strings.Join([]string{window, window, window, encode(octets[:a]), right, right, full, full, full}, "/"))
			}
		}
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Head", "Tail", "Extract", "Trim"} {
		requireText(t, plan, name+"  UTF-8 boundary checks=1")
	}
	for _, name := range []string{"Bytes", "Decode", "Strip"} {
		requireText(t, plan, name+"  fused byte windows=1")
		excludeText(t, plan, name+"  UTF-8 boundary checks=")
	}
	requireText(t, plan, "Evaluate  direct word reinterpretation")
	excludeText(t, plan, "Shared  UTF-8 boundary checks=")
	t.Logf("verified %d scalar-aligned windows in %d modes", len(inputs), len(cpuModes))

	direct := verifyCells(t, `Middle s ← text ⊥ (⊤ s)[1 … 1]
Pair raw ← text ⊥ raw[1u8 … 4u32]
End raw ← text ⊥ raw[1i64 … 4i64]
TakeBoth s ← text ⊥ ¯2 ↑ 3 ↑ ⊤ s
DropTake s ← text ⊥ ¯2 ↓ 4 ↑ ⊤ s
TakeDrop s ← text ⊥ ¯2 ↑ 1 ↓ ⊤ s
Copy word ←
    word ≡ "x" : "y"
    text ⊥ ⊤ word
⎕ std.io.console.Print (Middle "🐝") ≡ ""
⎕ std.io.console.Print (Pair b"[]XYZ") ≡ "]XY"
⎕ std.io.console.Print (End b"[]XYZ") ≡ "]XY"
⎕ std.io.console.Print (TakeBoth "aπb") ≡ "π"
⎕ std.io.console.Print (DropTake "abπ") ≡ "ab"
⎕ std.io.console.Print (TakeDrop "abπ") ≡ "π"
⎕ std.io.console.Print (Copy "🪴") ≡ "🪴"
⎕ std.io.console.Print (Copy 65u8) ≡ "A"
`, 8)
	requireText(t, direct, "Copy  guarded text round trips=1")

	// Fail on each interior byte of a complete scalar, from either
	// side. An effect before the slice must occur exactly once.
	compareFaults(t, `Broken word ←
    word ≡ "0" : text ⊥ 1 ↑ ⊤ "🐝"
    word ≡ "1" : text ⊥ 2 ↑ ⊤ "🐝"
    word ≡ "2" : text ⊥ 3 ↑ ⊤ "🐝"
    word ≡ "3" : text ⊥ 1 ↓ ⊤ "🐝"
    word ≡ "4" : text ⊥ 2 ↓ ⊤ "🐝"
    word ≡ "5" : text ⊥ 3 ↓ ⊤ "🐝"
    word ≡ "6" : text ⊥ (⊤ "a🐝z")[1 … 4]
    word ≡ "7" : text ⊥ (⊤ word)[0 … 2]
    raw ← (std.bytes.Unhex "6162ff63").bytes
    text ⊥ raw[1 … 3]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Broken env.argv[0]
`, 9, "program.hap")
}
