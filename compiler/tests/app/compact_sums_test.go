package app

import (
	"fmt"
	"strings"
	"testing"
)

// Vary the starting offset of the same column so that every vector
// remainder and every position within a 128-byte group occurs. Compute
// each expected suffix directly from the independent Go input.
func testCompactSums(t *testing.T) {
	env := installed(t)
	src := env.write(t, slotEquations+`
Total data ← +/ (data.items ∷ i32[·])
Linear xs∷i32[·] ← +/ 7i32 - 3i32 × xs
Orbit xs ←
    n ← ≢ xs
    +/ xs[n ∣ 9 - ⍳ n]
Check data ←
    Suffix i ←
        v ← i ↓ data.items
        total ← One ⟨run: Total, input: ⟨items: v⟩⟩
        total.single ≠ data.sums[i] : false
        (Linear v) ≠ data.linear[i] : false
        (Orbit v) = data.sums[i]
    ∧/ Suffix¨ ⍳ ≢ data.sums
a ← ⎕ std.io.console.ReadI32 ⟨⟩
b ← ⎕ std.io.console.ReadI32 ⟨⟩
c ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Check ⟨items: a, sums: b, linear: c⟩
`)
	avx2 := strings.Contains(env.compiler(t, "host"), "AVX2=1")
	var cases []string
	for _, mask := range []int64{255, 65535, 127, 7} {
		var input, sums, linear strings.Builder
		const n = 4235
		words := make([]int64, n)
		for i := range words {
			x := int64(709*i+37*i*i+133) & mask
			if i == n-2 {
				switch mask {
				case 127:
					x = 65535 // late widening to a word
				case 7:
					x = -11 // full-width fallback
				default:
					x = mask
				}
			}
			words[i] = x
			fmt.Fprintf(&input, "%d ", x)
		}
		for i := 0; i <= 128; i++ {
			var sum, transformed int64
			for _, x := range words[i:] {
				sum += x
				transformed += 7 - 3*x
			}
			fmt.Fprintf(&sums, "%d ", sum)
			fmt.Fprintf(&linear, "%d ", transformed)
		}
		cases = append(cases, input.String()+"\n"+sums.String()+"\n"+linear.String()+"\n")
	}
	for mode, flags := range cpuModes {
		plan := env.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
		if avx2 && mode < 2 {
			requireText(t, plan, "direct compact u8/u16", "Total  bounded sum method over borrowed argument", "hp_try_modular_sum")
		} else {
			excludeText(t, plan, "direct compact u8/u16")
		}
		exe := env.build(t, src, fmt.Sprintf("compactsum%d", mode), flags...)
		for _, input := range cases {
			env.success(t, exe, input, "true")
		}
	}
	t.Logf("verified %d suffixes per mode with three consumers", 129*len(cases))
}
