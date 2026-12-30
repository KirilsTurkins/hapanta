package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// A byte mask followed by a comparison is a predicate on the
// original bytes. Check every possible value, then exercise all
// positions, shifts and tails across several machine vector widths.
func testByteTransforms(t *testing.T) {
	const ops = `Low x ← (x ∧∵ 15u8) = 3u8
High x ← 160u8 = 240u8 ∧∵ x
Folded x ← (32u8 ∨∵ x) ∊ b"az-"
Flip x ← (x ⊻∵ 128u8) < 17u8
Complement x ← 210u8 ≤ ¬∵ x
Bits x ← 64u8 = (x ⊻∵ 51u8) ∧∵ 85u8
Mix x ← ((x ∧∵ 7u8) = 1u8) ∨ (128u8 ∨∵ x) > 242u8
Deep x ← 45u8 < (¬∵ (x ∨∵ 64u8) ⊻∵ 170u8) ∧∵ 117u8
Unset x ← (0u8 ∧∵ x) = 0u8
Both x ←
    y ← x ∧∵ 15u8
    ⟨byte: y, flag: 3u8 = y⟩
Odd x ←
    1u8 = x ∧∵ 1u8 : "a"
    "b"
Clear x ←
    0u8 = 37u8 ∧∵ x : "c"
    "d"
Scalar x ← (¬∵ (x ∧∵ 51u8) ∨∵ 136u8) ⊻∵ 171u8
`
	const program = ops + `Evaluate line ←
    x ← 1 ↓ (std.bytes.Unhex line).bytes
    [Low x ⋄ High x ⋄ Folded x ⋄ Flip x ⋄ Complement x ⋄ Bits x ⋄ Mix x ⋄ Deep x ⋄ Unset x]
`
	var lines, want []string
	var samples [][]byte
	for n := 0; n < 100; n++ {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(131*i + 17*n)
		}
		samples = append(samples, data)
	}
	for n := range 256 {
		samples = append(samples, []byte{byte(n)})
	}
	for _, n := range []int{129, 255, 256, 257, 511, 1027} {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(137*i + 95*n)
		}
		samples = append(samples, data)
	}
	for _, data := range samples {
		lines = append(lines, "54"+hex.EncodeToString(data))
		var flags []bool
		for _, keep := range []func(byte) bool{
			func(x byte) bool { return x&15 == 3 },
			func(x byte) bool { return x&240 == 160 },
			func(x byte) bool { return strings.IndexByte("az-", x|32) >= 0 },
			func(x byte) bool { return (x ^ 128) < 17 },
			func(x byte) bool { return ^x >= 210 },
			func(x byte) bool { return (x^51)&85 == 64 },
			func(x byte) bool { return x&7 == 1 || (x|128) > 242 },
			func(x byte) bool { return ^((x|64)^170)&117 > 45 },
			func(x byte) bool { return true },
		} {
			for _, x := range data {
				flags = append(flags, keep(x))
			}
		}
		want = append(want, fmt.Sprintf("[9,%d] %v", len(data), flags))
	}
	plan := checkLineModes(t, tool(t), program, lines, want, cpuModes)
	for _, name := range []string{"Low", "High", "Folded", "Flip", "Complement", "Bits", "Mix", "Deep", "Unset"} {
		requireText(t, plan, name+"  fused byte classes=1")
	}
	t.Logf("verified %d arrays of transformed predicates in %d modes", len(lines), len(cpuModes))

	const scalars = ops + `Evaluate line ←
    x ← (std.bytes.Unhex line).bytes[0]
    (Odd x) , (Clear x) , ":" , std.text.Show ⊥ Scalar x
`
	lines, want = nil, nil
	for i := range 256 {
		x := byte(i)
		one, two := "b", "d"
		if x&1 != 0 {
			one = "a"
		}
		if x&37 == 0 {
			two = "c"
		}
		lines = append(lines, fmt.Sprintf("%02x", x))
		want = append(want, fmt.Sprintf("%s%s:%d", one, two, ^((x&51)|136)^171))
	}
	plan = checkLineModes(t, tool(t), scalars, lines, want, cpuModes)
	requireText(t, plan, "Odd  direct bit tests=1", "Clear  direct bit tests=1", "Scalar  inline scalar operations=")

	const consumers = `Count x ← ≢ ⍸ (x ∧∵ 15u8) = 3u8
Pick x ← x[(x ∧∵ 15u8) = 3u8]
Keys x ← u32 ⍸ (x ∧∵ 15u8) = 3u8
Any x ← ∨/ (x ∧∵ 15u8) = 3u8
Every x ← ∧/ (x ∧∵ 15u8) = 3u8
Find x ← ((x ∧∵ 15u8) = 3u8) ⍳ true
Separate x ←
    a ← ⍸ (x ∧∵ 15u8) = 3u8
    b ← ⍸ x = 0u8
    ⟨a: a, b: b⟩
Evaluate line ←
    x ← 1 ↓ (std.bytes.Unhex line).bytes
    n ← Count x
    select ← Pick x
    select ≢ x[Keys x] : ↯ "positions"
    (Any x) ≢ (n > 0) : ↯ "any"
    (Every x) ≢ (n = ≢ x) : ↯ "all"
    parts ← Separate x
    parts.b ≢ ⍸ x = 0u8 : ↯ "mixed predicates"
    select ≢ x[parts.a] : ↯ "untyped"
    first ← Find x
    n = 0 : std.text.Show first ≡ ⟨absent: ⟨⟩⟩
    (std.text.Show first.found) , ":" , (std.text.Show n) , ":" , std.bytes.Hex select
`
	lines, want = nil, nil
	for _, data := range samples {
		var selected []byte
		first := -1
		for i, x := range data {
			if x&15 == 3 {
				if first < 0 {
					first = i
				}
				selected = append(selected, x)
			}
		}
		lines = append(lines, "54"+hex.EncodeToString(data))
		if first < 0 {
			want = append(want, "true")
		} else {
			want = append(want, fmt.Sprintf("%d:%d:%s", first, len(selected), hex.EncodeToString(selected)))
		}
	}
	plan = checkLineModes(t, tool(t), consumers, lines, want, cpuModes)
	for _, name := range []string{"Count", "Pick", "Keys", "Any", "Every", "Find", "Separate"} {
		requireText(t, plan, name+"  fused byte classes=")
	}
	excludeText(t, plan, "Separate  shared byte searches=")

	plan = verifyCells(t, ops+`⎕ Saved x ←
    low ← x.data ∧∵ 15u8
    keep ← low = 3u8
    _ ← ⎕ std.io.console.Print keep
    ⟨low: low, next: 1 + x.n⟩
⎕ Check n ←
    y ← ⎕ Saved ⟨data: 19u8, n: n⟩
    ⎕ std.io.console.Print y ≡ ⟨low: 3u8, next: 1152921504606846976⟩
⎕ std.io.console.Print (Low (2u8‿3u8)@[byte]) ≡ (false‿true)@[byte]
⎕ std.io.console.Print (Low [2u8‿3u8 ⋄ 19u8‿4u8]) ≡ [false‿true ⋄ true‿false]
⎕ std.io.console.Print (∷ Low u8[3]) ≡ flag[3]
⎕ std.io.console.Print (Both 19u8‿20u8) ≡ ⟨byte: 3u8‿4u8, flag: true‿false⟩
⎕ Check 1152921504606846975
`, 6)
	requireText(t, plan, "Saved  request continuations=1")
	excludeText(t, plan, "Both  fused byte classes=", "Saved  fused byte classes=")
	compareFaults(t, ops+`Bad key ←
    key ≡ "0" : Odd [1u8]
    key ≡ "1" : Clear 37u8‿0u8
    key ≡ "2" : Low 7
    key ≡ "3" : Scalar "x"
    key ≡ "4" : Complement 8i64
    key ≡ "5" : High true
    u8 ⍸ (15u8 ∧∵ [257] ▽ [3u8]) = 3u8
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 7, "program.hap")
}
