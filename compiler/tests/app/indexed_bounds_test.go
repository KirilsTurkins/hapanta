package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestIndexedBounds(t *testing.T) {
	const lookup = `
Lookup d ←
    scores ← d.x ∷ i32[·]
    probes ← d.probes ∷ i32[·]
    +/ scores[probes]
`
	env := installed(t)
	src := env.write(t, indexedExamples+lookup+`
x ← ⎕ std.io.console.ReadI32 ⟨⟩
a ← ⎕ std.io.console.ReadI32 ⟨⟩
q ← ⎕ std.io.console.ReadI32 ⟨⟩
k ← ⎕ std.io.console.ReadI32 ⟨⟩
d ← ⟨x: x, keys: k, locations: a, probes: q⟩
⎕ std.io.console.Print Price d
⎕ std.io.console.Print Lookup d
⎕ std.io.console.Print Top d
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Lookup  checked indexed sum", "Price  checked indexed sum after permutation", "Top  maximum of bucket sums")
	exes := []string{env.build(t, src, "indexed", "--max256"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	for _, n := range []int{15, 16, 17, 32, 33, 67} {
		for _, extra := range []int{-1, -2, -2147483648, 2147483647} {
			var values, locations, probes, keys strings.Builder
			for j := range n {
				x, key, probe := 0, 3, 1
				if j == 0 {
					x, key = extra, 511
				}
				if j == n-1 {
					probe = 0
				}
				fmt.Fprint(&values, x, " ")
				fmt.Fprint(&locations, j, " ")
				fmt.Fprint(&probes, probe, " ")
				fmt.Fprint(&keys, key, " ")
			}
			input := values.String() + "\n" + locations.String() + "\n" + probes.String() + "\n" + keys.String() + "\n"
			want := fmt.Sprintf("%d\n%d\n%d", extra, extra, max(0, extra))
			for _, exe := range exes {
				env.success(t, exe, input, want)
			}
		}
	}
	// The thirty-second cell still belongs to the vector loop. Check
	// both it and the scalar suffix, and an unused unrepresentable price.
	compareFaults(t, indexedExamples+lookup+`
Fail "0" ← Lookup ⟨x: [0i32], probes: (([31] ▽ [0i32]) , [1i32])⟩
Fail "1" ← Lookup ⟨x: [0i32], probes: (([32] ▽ [0i32]) , [1i32])⟩
Fail "2" ← Price ⟨x: ¯1i32‿2i32, locations: 1i32‿0i32, probes: (([15] ▽ [0i32]) , [2i32])⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Fail env.argv[0]
`, 3, "outside axis")
	compareFaults(t, indexedExamples+lookup+`
Fail "0" ← Price ⟨x: 2147483647i32‿1i32‿¯2i32, locations: 1i32‿0i32‿2i32, probes: 1i32‿0i32‿2i32⟩
Fail "1" ← Top ⟨x: 2147483647i32‿1i32‿¯2i32, keys: 511i32‿511i32‿511i32⟩
Fail "2" ← Lookup ⟨x: 2147483647i32‿1i32‿¯2i32, probes: 0i32‿1i32‿2i32⟩
Fail "3" ← Top ⟨x: 2147483647i32‿2147483647i32‿2i32, keys: 1i32‿1i32‿1i32⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Fail env.argv[0]
`, 4, "overflow")
}
