package app

import (
	"fmt"
	"math/big"
	"math/rand"
	"sort"
	"strings"
	"testing"
)

func weightInput(rng *rand.Rand, n int, kind string) (string, []int) {
	// Random cuts include zero-length runs at either end or in the middle.
	runs := 2 + rng.Intn(31)
	cuts := make([]int, runs+1)
	cuts[runs] = n
	for i := 1; i < runs; i++ {
		cuts[i] = rng.Intn(n + 1)
	}
	sort.Ints(cuts)
	values := make([]string, runs)
	counts := make([]int, runs)
	dense := make([]int, n)
	for i := range values {
		v := rng.Intn(46) - 23
		if v >= 0 {
			v++
		}
		counts[i] = cuts[i+1] - cuts[i]
		values[i] = maskCell(kind, float64(v))
		for j := cuts[i]; j < cuts[i+1]; j++ {
			dense[j] = v
		}
	}
	return ordinalStrand(counts) + " ▽ " + strings.Join(values, "‿"), dense
}

func TestWeights(t *testing.T) {
	env := installed(t)
	rng := rand.New(rand.NewSource(574323))
	var out strings.Builder
	lengths := []int{0, 1, 7, 8, 17, 32, 63, 64, 127, 512, 2049}
	for i := 0; i < 90; i++ {
		n := lengths[rng.Intn(len(lengths))]
		kind := []string{"", "i32"}[i%2]
		left, x := weightInput(rng, n, kind)
		right, y := weightInput(rng, n, kind)
		sum, low, high := 0, 0, 0
		var ratio big.Rat
		for j, a := range x {
			b := y[j]
			v := (a+1)*b - a
			sum += v
			if j == 0 || v < low {
				low = v
			}
			if j == 0 || v > high {
				high = v
			}
			if kind == "" {
				ratio.Add(&ratio, big.NewRat(int64(a), int64(b)))
			}
		}
		fmt.Fprintf(&out, "\"Run partition %d\" ⊨\n    x ← %s\n    y ← %s\n    z ← ((x + 1%s) × y) - x\n", i, left, right, kind)
		fmt.Fprintf(&out, "    (+/ z) ≡ %s\n    (≢ z) ≡ %d\n    (⍴ x) ≡ [%d]\n", maskCell(kind, float64(sum)), n, n)
		if n != 0 {
			fmt.Fprintf(&out, "    (⌊/ z) ≡ %s\n    (⌈/ z) ≡ %s\n", maskCell(kind, float64(low)), maskCell(kind, float64(high)))
		}
		if kind == "" {
			fmt.Fprintf(&out, "    (+/₂ x ÷ y) ≡ %sr%s\n", productLiteral(ratio.Num()), ratio.Denom())
		}
	}
	app := env.write(t, out.String())
	checkPlan(t, env.compiler(t, "explain", app, "--tests", "--ir"), exactly(180, "hp_run_repeat"))
	for _, opts := range bothModes {
		env.test(t, app, 90, opts...)
	}

	// Reject a materializing plan before starting the billion-element case.
	app = env.write(t, `"Sparse billion" ⊨
    x ← 800000000‿200000000 ▽ 4‿¯7
    y ← 100000000‿900000000 ▽ 9‿3
    (+/ x × y) ≡ 7800000000
    (+/₂ ×⍨ x) ≡ 22600000000
    (≢ x) ≡ 1000000000
`)
	checkPlan(t, env.compiler(t, "explain", app, "--tests", "--ir"), exactly(2, "hp_run_repeat"), exactly(0, "hp_repeat "))
	env.test(t, app, 1)
	var routes strings.Builder
	for i := 0; i < 8; i++ {
		fmt.Fprintf(&routes, "Route \"x%d\" ← %d\n", i, i)
	}
	failures := []struct{ body, reason string }{
		{`x∷ℤ Conflict y∷ℤ ← y - x
a ← ⍳ 3
b ← ⍳ 5
z ← a Conflict b
`, "frames do not agree"},
		{`Head x∷ℤ[2] ← +/ x
v ← ⍳ 3
z ← Head v
`, "lengths 2 and 3"},
		{routes.String() + `Old x ← Route x
Route "new" ← 9
answer ← Old "new"
`, "no matching equation"},
		{routes.String() + `Route "new" ← "hello"
answer ← Route¨ 100‿3 ▽ "x1"‿"new"
`, "unequal result cells"},
		{routes.String() + `answer ← Route¨ 5‿0‿17‿1 ▽ "x1"‿"unknown"‿"x2"‿"missing"
`, "no matching equation for text"},
		{routes.String() + `Route "bad" ← 3 ÷ 0
answer ← Route¨ 11‿2 ▽ "x0"‿"bad"
`, "at index 11"},
		{`x ← 10‿¯2 ▽ [⟨code: 5⟩ ⋄ ⟨code: 6⟩]
y ← x.missing
`, "nonnegative machine integer"},
		{`x ← 8‿10 ▽ [⟨code: 5⟩ ⋄ ⟨code: 6⟩]
y ← x.missing
`, "missing field missing"},
		{routes.String() + `answer ← Route¨ 177‿29 ▽ "x5"‿"unknown"
`, "no matching equation"},
		{`v ← 47‿2 ▽ 0i32‿¯2147483648i32
z ← +/ - v
`, "at index 47"},
		{`v ← 64‿11 ▽ 3i32‿¯2147483648i32
z ← +/ v
`, "at index 65"},
		{`v ← [200] ▽ [¯1i32]
z ← ¯2147483648i32 +/ v
`, "at index 0"},
		{`v ← (10‿11)@[x] ▽ (4‿5)@[x]
z ← +/@y v
`, "missing axis y"},
	}
	for _, tc := range failures {
		env.fault(t, tc.body, tc.reason)
	}
	t.Logf("90 weighted expressions, a billion logical elements and %d matched failures", len(failures))
}
