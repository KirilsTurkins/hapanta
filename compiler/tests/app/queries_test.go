package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestByteQueries(t *testing.T) {
	t.Run("blocks", testByteBlocks)
	t.Run("flags", testByteFlags)
	t.Run("fallback", testQueryFallback)
}

func testByteBlocks(t *testing.T) {
	u8 := machineInt{"u8", 8, false}
	data := make([]uint64, 275)
	for i := range data {
		data[i] = uint64((i*71 + 33) & 255)
	}
	thresholds := []uint64{0, 255, 1, 128, 127, 254, 64, 44, 10, 170, 7}
	for i, x := range thresholds {
		data[i*23] = x
	}
	ops := []struct {
		name, op string
		compare  func(uint64, uint64) bool
	}{
		{"Equal", "=", func(a, b uint64) bool { return a == b }},
		{"NotEqual", "≠", func(a, b uint64) bool { return a != b }},
		{"Below", "<", func(a, b uint64) bool { return a < b }},
		{"Above", ">", func(a, b uint64) bool { return a > b }},
		{"AtMost", "≤", func(a, b uint64) bool { return a <= b }},
		{"AtLeast", "≥", func(a, b uint64) bool { return a >= b }},
	}
	var spec strings.Builder
	spec.WriteString("Position ⟨absent: _⟩ ← ¯1\nPosition ⟨found: i⟩ ← i\n")
	fmt.Fprintf(&spec, "payload ← %s\nkeys ← %s\n", u8.strand(data), u8.strand(thresholds))
	for _, op := range ops {
		fmt.Fprintf(&spec, `k∷u8 %[1]s x∷u8[·] ←
    Odd x∷u8[·] ←
        0 = ≢ x : false
        ⊻/ x %[2]s k
    ⟨all: ∧/ x %[2]s k, any: ∨/₂ x %[2]s k, count: ≢ ⍸ x %[2]s k,
      first: Position (x %[2]s k) ⍳ true, miss: Position (k %[2]s x) ⍳ false,
      odd: Odd x, positions: ⍸ x %[2]s k, reverse: ⍸ k %[2]s x⟩
`, op.name, op.op)
	}
	spec.WriteString(`⎕ Check n ←
    n > 257 : 0
    start ← 17 ∣ n
    x ← n ↑ start ↓ payload
    k ← keys[11 ∣ n]
`)
	for i, op := range ops {
		fmt.Fprintf(&spec, "    got%d ← ⎕ std.io.console.Print k %s x\n", i, op.name)
	}
	spec.WriteString(`    ⎕ Check n + 1
⎕ Main _ ⇐
    marks ← ⎕ std.io.console.Print ⍸ 10u8 = 5 ↑ 1 ↓ 0u8‿10u8‿10u8‿0u8‿255u8‿10u8
    ⎕ Check 0
`)
	expected := []string{"[0 1 4]"}
	for n := 0; n <= 257; n++ {
		start := n % 17
		block, k := data[start:start+n], thresholds[n%len(thresholds)]
		for _, op := range ops {
			var match, reverse []int
			first, miss := -1, -1
			for i, x := range block {
				if op.compare(x, k) {
					match = append(match, i)
					if first < 0 {
						first = i
					}
				}
				if op.compare(k, x) {
					reverse = append(reverse, i)
				} else if miss < 0 {
					miss = i
				}
			}
			expected = append(expected, fmt.Sprintf("⟨all: %t, any: %t, count: %d, first: %d, miss: %d, odd: %t, positions: %v, reverse: %v⟩", len(match) == n, len(match) > 0, len(match), first, miss, len(match)%2 != 0, match, reverse))
		}
	}
	app := source(t, spec.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_byte_query "); n != 49 || !strings.Contains(ir, "hp_borrow_drop") {
		t.Fatalf("expected 49 fused byte comparisons and one borrowed input, got %d\n%s", n, ir)
	}
	for _, opts := range [][]string{{"--no-opt"}, {"--scalar"}, {"--sse2"}, {"--max256"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testByteFlags(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Lt x ← x < 128u8
Eq x ← x = 170u8
⎕ std.io.console.Print Eq 2‿2 ⍴ 170u8‿0u8‿1u8‿170u8
⎕ std.io.console.Print Lt (b"abc")@[byte]
⎕ std.io.console.Print Lt 4u8
⎕ std.io.console.Print flag[3] ≡ ∷ Lt u8[3]
⎕ std.io.console.Print Eq 1 ↓ 7u8‿170u8‿25u8
`)
	expected := []string{"[2,2] [true false false true]", "[byte:3] [true true true]", "true", "true", "[true false]"}
	bytes := make([]byte, 303)
	for i := range bytes {
		bytes[i] = byte(i*131 + 15)
	}
	keys := []byte{0, 1, 7, 128, 127, 254, 255, 170}
	fmt.Fprintf(&code, "payload ← %s\n", byteStrand(bytes))
	ops := []struct {
		symbol  string
		compare func(byte, byte) bool
	}{
		{"=", func(a, b byte) bool { return a == b }},
		{"≠", func(a, b byte) bool { return a != b }},
		{"<", func(a, b byte) bool { return a < b }},
		{"≤", func(a, b byte) bool { return a <= b }},
		{">", func(a, b byte) bool { return a > b }},
		{"≥", func(a, b byte) bool { return a >= b }},
	}
	code.WriteString("k∷u8 Inspect n ←\n    x ← n ↑ 5 ↓ payload\n")
	var rows []string
	for _, op := range ops {
		rows = append(rows, "x "+op.symbol+" k", "k "+op.symbol+" x")
	}
	fmt.Fprintf(&code, "    [%s]\n", strings.Join(rows, " ⋄ "))
	for n := 0; n <= 257; n++ {
		if n > 100 && n < 250 && n != 127 && n != 128 && n != 129 {
			continue
		}
		key := keys[n%len(keys)]
		fmt.Fprintf(&code, "⎕ std.io.console.Print %du8 Inspect %d\n", key, n)
		var flags []bool
		for _, op := range ops {
			for _, rev := range []bool{false, true} {
				for _, x := range bytes[5 : 5+n] {
					if rev {
						flags = append(flags, op.compare(key, x))
					} else {
						flags = append(flags, op.compare(x, key))
					}
				}
			}
		}
		expected = append(expected, fmt.Sprintf("[12,%d] %v", n, flags))
	}
	src := source(t, code.String())
	ir := run(t, "explain", src, "--ir")
	requireText(t, ir, "dense byte flags", "filter.flags")
	for _, opts := range [][]string{{"--scalar"}, {"--sse2"}, {"--max256"}, nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", src}, opts...)...), expected)
	}
}

func testQueryFallback(t *testing.T) {
	program := `Identity x ← x
Try i ←
    i ≡ "0" : ⍸ 10u8 ≠ Identity 3
    i ≡ "1" : ⍸ (Identity 10u8) = 10u8
    i ≡ "2" : ≢ ⍸ (Identity 2‿2 ⍴ b"abcd") < 10u8
    i ≡ "3" : ∧/ 10u8 ≤ 1 ↓ Identity 1i32‿2i32‿3i32
    i ≡ "4" : ∨/₂ (Identity "hello") > 10u8
    i ≡ "5" : ⊻/ (0 ↑ b"") < 10u8
    i ≡ "6" : ⊻/₂ 10u8 = 0 ↑ b""
    i ≡ "7" : ((Identity 3) < 10u8) ⍳ true
    i ≡ "8" : ((Identity 2‿2 ⍴ b"abcd") = 10u8) ⍳ false
    i ≡ "9" : (10u8 ≠ Identity 3u8) ⍳ true
    i ≡ "10" : (1 ↓ b"abcd") ⍳ 3i32
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`
	compareFaults(t, program, 11, "")
	app := source(t, `Probe x ←
    ⟨a: ∨/₂ x = 97u8, b: ∧/ 97u8 ≤ x, c: ⊻/ x > 97u8⟩
⎕ std.io.console.Print Probe 2‿2 ⍴ b"abcd"
⎕ std.io.console.Print (Probe u8[2]) ≡ ⟨a: flag, b: flag, c: flag⟩
⎕ std.io.console.Print (1 ↓ b"abcb") ⍳ 98u8‿99u8‿10u8
⎕ std.io.console.Print (1 ↓ 1‿2‿3) ⍳ 2
⎕ std.io.console.Print (1 ↓ 1.0f64‿2.0f64‿3.0f64) ⍳ 2.0f64
⎕ std.io.console.Print (1 ↓ true‿false‿true) ⍳ true‿false
⎕ std.io.console.Print ((1 ↓ b"abcd") = 98u8) ⍳ false‿true
`)
	if a, b := run(t, "run", app), run(t, "run", app, "--no-opt"); a != b {
		t.Fatalf("fallback mismatch %q, want %q", a, b)
	}
}
