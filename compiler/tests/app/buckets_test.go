package app

import (
	"fmt"
	"testing"
)

// The first two quotients share the induction variable and denominator.
// The third uses one bin too many, and Other divides by n+1.
func TestBucketScales(t *testing.T) {
	env := installed(t)
	src := env.write(t, `Buckets n ←
    s Step i ←
        a ← ⌊ (113 × i) ÷ n
        b ← ⌊ (i × 4095) ÷ n
        c ← ⌊ (4096 × i) ÷ n
        (3 ∣ i) = 1 : s + (101 × a) + c
        s + (b × i) + a
    0 Step/ ⍳ n
Other n ←
    s Step i ← s + ⌊ (113 × i) ÷ n + 1
    0 Step/ ⍳ n
data ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ data[0]
⎕ std.io.console.Print Buckets n
⎕ std.io.console.Print Other n
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "exact bucket scales=2")
	checkPlan(t, ir, exactly(1, "exact bucket scales="))
	fast := env.build(t, src, "native")
	plain := env.build(t, src, "plain", "--no-opt")
	for _, n := range []int{0, 1, 2, 3, 7, 16, 112, 113, 114, 339, 1001, 2048, 4095, 4096, 4097, 65533, 524289} {
		var total, other int64
		for i := range int64(n) {
			a := 113 * i / int64(n)
			b := 4095 * i / int64(n)
			if i%3 == 1 {
				total += 101*a + 4096*i/int64(n)
			} else {
				total += b*i + a
			}
			other += 113 * i / int64(n+1)
		}
		input, want := fmt.Sprintln(n), fmt.Sprintf("%d\n%d", total, other)
		env.success(t, fast, input, want)
		if n <= 4097 {
			env.success(t, plain, input, want)
		}
	}
}
