package app

import (
	"fmt"
	"math"
	"math/rand"
	"sort"
	"strings"
	"testing"
)

// The two grades are independent, stable sorts. The language orders
// unordered floats last in both directions. Reversing the second sort
// changes which input position each selected rank describes.
func rankCases(out *strings.Builder, rng *rand.Rand, kind string, n int) {
	fmt.Fprintf(out, "\"%s stable ranks on %d keys\" ⊨\n", kind, n)
	scores := make([]float64, n)
	for i := range scores {
		scores[i] = float64(rng.Intn(15) - 7)
	}
	if kind == "i32" {
		scores[0], scores[n-1] = math.MinInt32, math.MaxInt32
	} else {
		fmt.Fprintf(out, "    nan ← 0%[1]s ÷ 0%[1]s\n    inf ← 1%[1]s ÷ 0%[1]s\n    low ← - inf\n", kind)
		scores[0] = math.NaN()
		if n >= 3 {
			scores[1], scores[n-1] = math.Copysign(0, -1), 0
		}
		if n >= 7 {
			scores[3], scores[n-2], scores[n/2+1] = math.Inf(1), math.Inf(-1), math.NaN()
		}
	}
	cells := make([]string, n)
	for i, v := range scores {
		switch {
		case math.IsInf(v, 1):
			cells[i] = "inf"
		case math.IsInf(v, -1):
			cells[i] = "low"
		default:
			cells[i] = maskCell(kind, v)
		}
	}
	literal := strings.Join(cells, "‿")
	if n == 1 {
		literal = "[" + literal + "]"
	}
	fmt.Fprintln(out, "    x ←", literal)
	positions := []int{0, -1, 1 % n, n / 2, rng.Intn(n), rng.Intn(n) - n}
	query := strings.ReplaceAll(ordinalStrand(positions), "-", "¯")
	grades := []string{"⍋", "⍒"}
	for primary, grade := range grades {
		order := make([]int, n)
		for i := range order {
			order[i] = i
		}
		sort.SliceStable(order, func(i, j int) bool {
			a, b := scores[order[i]], scores[order[j]]
			if math.IsNaN(a) || math.IsNaN(b) {
				return math.IsNaN(b) && !math.IsNaN(a)
			}
			if primary == 1 {
				return a > b
			}
			return a < b
		})
		for inverse, second := range grades {
			ranks := make([]int, n)
			for i := range ranks {
				ranks[i] = i
			}
			sort.SliceStable(ranks, func(i, j int) bool {
				a, b := order[ranks[i]], order[ranks[j]]
				if inverse == 1 {
					return a > b
				}
				return a < b
			})
			want := make([]int, len(positions))
			for i, p := range positions {
				want[i] = ranks[(p+n)%n]
			}
			name := fmt.Sprintf("r%d%d", primary, inverse)
			fmt.Fprintf(out, "    %s ← %s %s x\n    %s[%s] ≡ %s\n", name, second, grade, name, query, ordinalStrand(want))
			fmt.Fprintf(out, "    %s[¯1] ≡ %d\n    %s[0] ≡ %d\n", name, ranks[n-1], name, ranks[0])
		}
	}
}

func TestRanks(t *testing.T) {
	env := installed(t)
	rng := rand.New(rand.NewSource(675120))
	var out strings.Builder
	lengths := []int{1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129, 257}
	for _, kind := range []string{"f32", "f64", "i32"} {
		for _, n := range lengths {
			rankCases(&out, rng, kind, n)
		}
	}
	app := env.write(t, out.String())
	groups := 3 * len(lengths)
	plan := env.compiler(t, "explain", app, "--tests", "--ir")
	checkPlan(t, plan, exactly(groups*4, "stable rank by counting, 8 positions"), exactly(0, "hp_perm_"))
	for _, flags := range cpuModes {
		env.test(t, app, groups, flags...)
	}
	env.test(t, app, groups, "--no-opt", "--scalar")
	app = env.write(t, `"Nine requested positions" ⊨
    x ← 8i32‿4i32‿2i32
    ranks ← ⍋ ⍒ x
    ranks[0‿2‿1‿0‿2‿1‿2‿1‿1] ≡ 0‿2‿1‿0‿2‿1‿2‿1‿1
"An escaping permutation" ⊨
    x ← 8i32‿4i32‿2i32
    p ← ⍋ x
    r ← ⍋ p
    p[1] ≡ 1
    r[0] ≡ 2
"Large array with boundary ties" ⊨
    x ← (1048577‿2‿1048577 ▽ 7i32‿3i32‿7i32) ∷ i32[2097156]
    ranks ← ⍋ ⍒ x
    ranks[0‿1048576‿1048577‿1048578‿1048579‿¯1] ≡ 0‿1048576‿2097154‿2097155‿1048577‿2097153
`)
	plan = env.compiler(t, "explain", app, "--tests", "--ir")
	checkPlan(t, plan, exactly(1, "stable rank by counting"), atLeast(2, "hp_perm_inverse"))
	env.test(t, app, 3)
	for _, tc := range []struct {
		n     int
		index string
	}{{0, "0"}, {7, "¯8"}, {7, "7"}} {
		env.fault(t, fmt.Sprintf("x ← ([%[1]d] ▽ [1i32]) ∷ i32[%[1]d]\nr ← ⍒ ⍋ x\nv ← r[%[2]s]\n", tc.n, tc.index), "outside axis")
	}
	t.Logf("%d rank queries across %d positions and 3 matched diagnostics", groups*4, groups*32)
}
