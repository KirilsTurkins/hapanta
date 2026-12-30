package app

import (
	"fmt"
	"math"
	"math/rand"
	"strings"
	"testing"
)

const crossingCounts = `
Wide d ←
    x ← d.vector ∷ i32[·]
    ((≢ ⍸ x ≥ 75i32) + 2 × ≢ ⍸ 2203i32 > x) + 5 × ≢ ⍸ x ≥ 65599i32
Narrow d ←
    x ← d.vector ∷ i32[·]
    (≢ ⍸ ¯32767i32 > x) + (≢ ⍸ x ≥ 32767i32) - (≢ ⍸ x < 56i32) + ≢ ⍸ x ≥ 0i32
Split d ←
    x ← d.vector ∷ i32[·]
    (≢ ⍸ x ≥ 32768i32) + 5 × ≢ ⍸ x < 96i32
Distant d ←
    x ← d.vector ∷ i32[·]
    (≢ ⍸ x ≥ 99999i32) + ≢ ⍸ x < 0i32
Project v ← ⟨vector: (i32 ⍕ (i64 ⍕ v).packed).packed⟩
`

func TestThresholds(t *testing.T) {
	env := installed(t)
	src := env.write(t, crossingCounts+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
d ← Project v
⎕ std.io.console.Print Wide d
⎕ std.io.console.Print Narrow d
⎕ std.io.console.Print Split d
⎕ std.io.console.Print Distant d
`)
	plan := env.compiler(t, "explain", src, "--max256")
	if strings.Contains(plan, "AVX2=1") {
		checkPlan(t, plan, exactly(3, "packed threshold counts"), exactly(2, "shared reflection"))
	}
	fast := env.build(t, src, "packed", "--max256")
	slow := env.build(t, src, "plain", "--no-opt")
	rng := rand.New(rand.NewSource(3341))
	flag := func(x bool) int {
		if x {
			return 1
		}
		return 0
	}
	for _, n := range []int{8, 31, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 96, 112, 127, 128, 255, 1031, 30007} {
		var in strings.Builder
		var a, b, c, g int
		edges := []int{0, 1, 55, 56, 74, 75, 76, 95, 96, 2202, 2203, 32766, 32767, 32768, 65535, 65536, 65598, 65599, 65600, 99999, math.MaxInt32}
		if n%7 == 0 {
			edges = append([]int{math.MinInt32, -32768, -32767, -32766, -1}, edges...)
		}
		for j := range n {
			x := rng.Intn(100123)
			if j < len(edges) {
				x = edges[j]
			}
			fmt.Fprintf(&in, "%d ", x)
			a += flag(x >= 75) + 2*flag(x < 2203) + 5*flag(x >= 65599)
			b += flag(x < -32767) + flag(x >= 32767) - flag(x < 56) - flag(x >= 0)
			c += flag(x >= 32768) + 5*flag(x < 96)
			g += flag(x >= 99999) + flag(x < 0)
		}
		for _, exe := range []string{fast, slow} {
			env.success(t, exe, in.String()+"\n", fmt.Sprintf("%d\n%d\n%d\n%d", a, b, c, g))
		}
	}

	// The highest possible packed count and the first case above it.
	limit := env.write(t, crossingCounts+`
n ← ⎕ std.io.console.ReadI32 ⟨⟩
v ← [⊥ n[0]] ▽ [80000i32]
⎕ std.io.console.Print Wide Project v
`)
	large := env.build(t, limit, "large", "--max256")
	for _, n := range []int{524288, 1048560, 1048575, 1048576, 1048577} {
		env.success(t, large, fmt.Sprintf("%d\n", n), fmt.Sprint(n*6))
	}
}
