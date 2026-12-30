package app

import (
	"fmt"
	"strings"
	"testing"
)

// All 64 offsets can be selected at runtime. Use all possible short
// masks to compare positions with ordinary and packed integer vectors.
func testVectorIdentity(t *testing.T) {
	var flags, inputs, want []string
	for i := range 64 {
		flags = append(flags, fmt.Sprint(i*53%19 < 7))
	}
	const program = `FlagAt i ←
    flags ← %s
    flags[i]
Part x ←
    flags ← x = 1u8
    exact ← ⍸ x = 1u8
    typed ← u32 ⍸ x = 1u8
    a ← flags ≡ true‿false‿false‿true‿false‿true‿false‿false
    b ← 0‿3‿5 ≡ exact
    c ← typed ≡ 0u32‿3u32‿5u32
    d ← exact ≢ typed
    e ← ⟨positions: exact, flags: flags⟩ ≡ ⟨positions: 0‿3‿5, flags: true‿false‿false‿true‿false‿true‿false‿false⟩
    f ← ⊂ typed
    g ← f ≡ ⊂ 0u32‿3u32‿5u32
    (⍕ a) , ":" , (⍕ b) , ":" , (⍕ c) , ":" , (⍕ d) , ":" , (⍕ e) , ":" , ⍕ g
Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    i ← ⊥ data[0]
    (⍕ FlagAt i) , ":" , Part 1 ↓ data
`
	for i := range 256 {
		var line strings.Builder
		fmt.Fprintf(&line, "%02x", i%64)
		for j := range 8 {
			fmt.Fprintf(&line, "%02x", (i>>j)&1)
		}
		inputs = append(inputs, line.String())
		hit := i == 0x29
		want = append(want, fmt.Sprintf("%s:%t:%t:%t:true:%t:%t", flags[i%64], hit, hit, hit, hit, hit))
	}
	plan := checkLineModes(t, tool(t), fmt.Sprintf(program, strings.Join(flags, "‿")), inputs, want, cpuModes)
	requireText(t, plan, "FlagAt  pooled vector literals=1", "FlagAt  indexed literal reads=1", "Part  pooled vector literals=")
	t.Logf("verified %d flag masks in %d modes", len(inputs), len(cpuModes))

	const rules = `At i ←
    bits ← false‿true‿true‿false
    bits[i]
Static _ ←
    bits ← false‿true‿true‿false
    ⟨a: bits[1], b: bits[¯1], c: ≢ bits, d: ≢ ⍸ bits, e: ∧/ bits, f: ∨/ bits, g: ⊻/ bits⟩
Same _ ← 1‿2‿3 ≡ 1‿2‿3
Other _ ← 0‿1 ≢ 0u32‿1u32
OtherByte _ ← true‿false ≢ 1u8‿0u8
SameFlags _ ← true‿false ≡ true‿false
Difference _ ← "a"‿"bc" ≢ "ab"‿"c"
N x ← x ≡ 0‿3‿5
U x ← x ≡ 0u32‿3u32‿5u32
F x ← x ≡ false‿true‿true‿false
`
	plan = verifyCells(t, rules+`⎕ Saved n ←
    flags ← true‿false
    _ ← ⎕ std.io.console.Print flags[0]
    ⟨flags: flags, next: n + 1⟩
⎕ Check n ←
    result ← ⎕ Saved n
    ⎕ std.io.console.Print result ≡ ⟨flags: true‿false, next: 1152921504606846976⟩
⎕ std.io.console.Print (Static 0) ≡ ⟨a: true, b: false, c: 4, d: 2, e: false, f: true, g: false⟩
⎕ std.io.console.Print Same 0
⎕ std.io.console.Print Other 0
⎕ std.io.console.Print OtherByte 0
⎕ std.io.console.Print SameFlags 0
⎕ std.io.console.Print Difference 0
⎕ std.io.console.Print At ¯2
⎕ std.io.console.Print At 1u32
⎕ std.io.console.Print (At 3u8) ≡ false
⎕ std.io.console.Print (At 1‿3‿1) ≡ true‿false‿true
⎕ std.io.console.Print (At true‿true‿false‿false) ≡ false‿true
⎕ std.io.console.Print N 0‿3‿5
⎕ std.io.console.Print ¬ N 0‿3‿1152921504606846976
⎕ std.io.console.Print ¬ N 0‿3‿18446744073709551616
⎕ std.io.console.Print ¬ N (0‿3‿5)@[row]
⎕ std.io.console.Print U 0u32‿3u32‿5u32
⎕ std.io.console.Print ¬ U 0‿3‿5
⎕ std.io.console.Print F false‿true‿true‿false
⎕ std.io.console.Print ¬ F (false‿true‿true‿false)@[bit]
⎕ Check 1152921504606846975
`, 21)
	for _, name := range []string{"Same", "Other", "OtherByte", "SameFlags", "Difference", "Static"} {
		requireText(t, plan, name+"  folded vector observations=")
	}
	requireText(t, plan, "Saved  request continuations=1")
	compareFaults(t, rules+`Bad key ←
    key ≡ "0" : At 4
    key ≡ "1" : At ¯5
    key ≡ "2" : At 18446744073709551615u64
    At true‿false
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}
