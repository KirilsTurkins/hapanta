package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Exercise both the resident schedule and a table larger than the
// local L2. Each query is evaluated in Go independently of its order.
func TestLargeProbes(t *testing.T) {
	env := installed(t)
	src := env.write(t, indexedExamples+narrowColumns+`
values ← ⎕ std.io.console.ReadI32 ⟨⟩
queries ← ⎕ std.io.console.ReadI32 ⟨⟩
small ← Narrow 16 ↑ values
ids ← Narrow 16 ∣ ⊥ queries
places ← (i32 ⍕ 5i64‿2i64‿14i64‿7i64‿6i64‿3i64‿9i64‿1i64‿12i64‿11i64‿8i64‿4i64‿10i64‿15i64‿13i64‿0i64).packed
⎕ std.io.console.Print Table ⟨data: values, lookups: queries⟩
⎕ std.io.console.Print Price ⟨locations: places, x: small, probes: ids⟩
⎕ std.io.console.Print Top ⟨keys: ids, x: Narrow (≢ queries) ↑ values⟩
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "checked column widths for indexing", "checked indexed sum after permutation")
	native := env.build(t, src, "native")
	restricted := env.build(t, src, "limited", "--max256")
	scalar := env.build(t, src, "serial", "--scalar")
	rng := rand.New(rand.NewSource(464340))
	for _, n := range []int{512, 1 << 20} {
		var input strings.Builder
		values := make([]int, n)
		for j := range values {
			values[j] = rng.Intn(32)
			fmt.Fprint(&input, values[j], " ")
		}
		input.WriteByte('\n')
		var groups, prices [16]int
		for i, idx := range []int{5, 2, 14, 7, 6, 3, 9, 1, 12, 11, 8, 4, 10, 15, 13, 0} {
			prices[idx] = values[i]
		}
		total, revenue, top := 0, 0, 0
		for j := range min(n-3, 32771) {
			q := rng.Intn(n)
			if j%157 == 0 {
				q = n - 1
			}
			total += values[q]
			revenue += prices[q%16]
			groups[q%16] += values[j]
			top = max(top, groups[q%16])
			fmt.Fprint(&input, q, " ")
		}
		input.WriteByte('\n')
		for _, bin := range []string{native, restricted, scalar} {
			env.success(t, bin, input.String(), fmt.Sprintf("%d\n%d\n%d", total, revenue, top))
		}
	}
}
