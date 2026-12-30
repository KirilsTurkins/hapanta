package app

import (
	"fmt"
	"math"
	"math/rand"
	"slices"
	"strings"
	"testing"
)

func TestOrderQueries(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
Disagreements data ←
    a ← data.keys ∷ i32[·]
    Later i ← ≢ ⍸ a[i] > (i + 1) ↓ a
    +/ Later¨ ⍳ data.size
Agreements a ←
    Later i ← ≢ ⍸ ((1 + i) ↓ a) > a[i]
    +/ Later¨ ⍳ ≢ a
Longest data ←
    lengths Append i ←
        valid ← (i ↑ data.keys) < data.keys[i]
        lengths , [1i32 + 0i32 ⌈/ lengths[valid]]
    ⌈/ ([] ∷ i32[0]) Append/ ⍳ data.size
Descending a ←
    runs Extend i ←
        eligible ← a[i] < i ↑ a
        runs , [(0i32 ⌈/ runs[eligible]) + 1i32]
    ⌈/ ([] ∷ i32[0]) Extend/ ⍳ ≢ a
Distinct a ← ≢ ∪ a
Find data ←
    a ← data.keys ∷ i32[·]
    Search q ←
        r ← "found" ⍙ (a = q) ⍳ true
        r.exists : r.value
        data.size
    +/ Search¨ data.needles
sorted Before probes ← +/ (sorted ∷ i32[·]) ⍋ (probes ∷ i32[·])
EqualPairs a ←
    Later i ← ≢ ⍸ a[i] ≥ (1 + i) ↓ a
    +/ Later¨ ⍳ ≢ a
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
values ← n ↑ 1 ↓ v
sorted ← n ↑ (1 + n) ↓ v
probes ← (1 + 2 × n) ↓ v
input ← ⟨size: n, keys: values, needles: probes⟩
⎕ std.io.console.Print Disagreements input
⎕ std.io.console.Print Agreements values
⎕ std.io.console.Print Longest input
⎕ std.io.console.Print Descending values
⎕ std.io.console.Print Distinct values
⎕ std.io.console.Print Find input
⎕ std.io.console.Print sorted Before probes
`)
	plan := env.compiler(t, "explain", src, "--ir")
	checkPlan(t, plan, exactly(7, " = hp_try_order "))
	requireText(t, plan, "pair order via cumulative ranks", "ordered first-position scan", "insertion sum via cumulative ranks")
	excludeText(t, plan, "EqualPairs  pair order")
	modes := [][]string{nil, {"--max256"}, {"--scalar"}, {"--no-opt"}}
	var exes []string
	for k, flags := range modes {
		exes = append(exes, env.build(t, src, fmt.Sprintf("queries%d", k), flags...))
	}
	rng := rand.New(rand.NewSource(11246))
	sets := [][]int{
		{1}, {1, 1, 1, 1}, {5, 4, 0, 2, 2, 3, 1}, {255, 128, 64, 0, 1, 63, 64, 127, 254, 255},
		{1, 1000, 1, 999, -3, -3, 1000}, {math.MaxInt32, 0, -1, math.MinInt32, math.MaxInt32},
		{math.MaxInt32 - 8, math.MaxInt32 - 5, math.MaxInt32, math.MaxInt32 - 4},
	}
	for _, n := range []int{15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 130, 255, 256, 257, 511} {
		row := make([]int, n)
		for i := range row {
			row[i] = rng.Intn(256)
		}
		sets = append(sets, row)
	}
	for _, x := range sets {
		n := len(x)
		var pairs, up, inc, dec int
		rising, falling := make([]int, n), make([]int, n)
		for i, a := range x {
			rising[i], falling[i] = 1, 1
			for j, b := range x[:i] {
				if b > a {
					pairs++
					falling[i] = max(falling[i], falling[j]+1)
				}
				if b < a {
					up++
					rising[i] = max(rising[i], rising[j]+1)
				}
			}
			inc = max(inc, rising[i])
			dec = max(dec, falling[i])
		}
		sorted := slices.Clone(x)
		slices.Sort(sorted)
		probes := []int{x[0], x[n-1], x[n/2], 1, 2, -1, 0, math.MaxInt32, math.MinInt32}
		for i := 0; i < 14; i++ {
			probes = append(probes, rng.Intn(256))
		}
		var searches, lower int
		for _, q := range probes {
			at := slices.Index(x, q)
			if at < 0 {
				at = n
			}
			searches += at
			k, _ := slices.BinarySearch(sorted, q)
			lower += k
		}
		var row strings.Builder
		fmt.Fprint(&row, n)
		for _, items := range [][]int{x, sorted, probes} {
			for _, v := range items {
				fmt.Fprintf(&row, " %d", v)
			}
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d\n%d\n%d\n%d", pairs, up, inc, dec, len(slices.Compact(sorted)), searches, lower)
		for _, exe := range exes {
			env.success(t, exe, row.String()+"\n", want)
		}
	}
}
