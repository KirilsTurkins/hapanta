package app

import (
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

func TestStatistics(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
Population d ←
    u ← d.alpha ∷ i32[·]
    v ← d.beta ∷ i32[·]
    ≢ ⍸ 257i32 ≥ (u × u) + v × v
Masked d ←
    x ← d.alpha ∷ i32[·]
    y ← d.beta ∷ i32[·]
    +/ x[(y < 3i32) ∨ x = 5i32]
Cross d ←
    x ← d.alpha ∷ i32[·]
    y ← d.beta ∷ i32[·]
    (d.weight × ⊥ +/ x × y) - (⊥ +/ x) × ⊥ +/ y
Trace x ←
    v ← x ∷ i32[·]
    change ← v - [0i32] , ¯1 ↓ v
    (≢ ⍸ (∣ change) ≥ 8i32) + 2 × ≢ ⍸ change ≤ ¯1i32
Gaps d ←
    x ← d.alpha ∷ i32[·]
    y ← d.beta ∷ i32[·]
    ≢ ⍸ (y[2] = ¯3 ↓ x) ∧ y[0] ≠ 3 ↓ x
Window m ←
    values ← m ∷ i32[·,·]
    Filter z∷i32[·,·] ← (2 ↓ z) + (¯2 ↓ z) - 2i32 × 1 ↓ ¯1 ↓ z
    diff ← Filter ⍉ Filter values
    ≢ ⍸ 20i32 < , ∣ diff
Neighborhood frame ←
    values ← frame.samples ∷ i32[·,·]
    Stripe z∷i32[·,·] ← (2 ↓ z) + (¯2 ↓ z) + 1 ↓ ¯1 ↓ z
    totals ← Stripe ⍉ Stripe values
    ≢ ⍸ 155i32 ≤ , totals
Ignored x ←
    v ← x ∷ i32[·]
    k ← v[1234567]
    ≢ ⍸ v ≥ 1i32
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
x ← n ↑ 1 ↓ v
y ← n ↑ (1 + n) ↓ v
d ← ⟨alpha: x, beta: y, weight: 5 + n⟩
⎕ std.io.console.Print Population d
⎕ std.io.console.Print Masked d
⎕ std.io.console.Print Cross d
⎕ std.io.console.Print Trace x
⎕ std.io.console.Print Gaps d
⎕ std.io.console.Print Window 6‿n ⍴ 1 ↓ v
pixels ← (u8 ⍕ 6‿n ⍴ 17i32 + 1 ↓ v).packed
⎕ std.io.console.Print Neighborhood ⟨samples: (i32 ⍕ pixels).packed⟩
`)
	plan := env.compiler(t, "explain", src, "--ir")
	checkPlan(t, plan, exactly(7, " = hp_try_statistics "))
	excludeText(t, plan, "Ignored  shared array reduction")
	requireText(t, plan, "3 observations", "crop 2x2")
	if strings.Contains(plan, "AVX2=1") {
		requireText(t, plan, "fused plane loads")
	}
	hir := filepath.Join(env.work, "Observe.hir")
	env.compiler(t, "pack", src, "-o", hir)
	exes := []string{env.build(t, hir, "release", "--allow-unsigned")}
	for i, flags := range cpuModes {
		exes = append(exes, env.build(t, src, fmt.Sprintf("observe%d", i), flags...))
	}
	rng := rand.New(rand.NewSource(133))
	for _, n := range []int{4, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 23, 24, 31, 34, 65, 257, 1000} {
		cells := make([]int, 6*n)
		for i := range cells {
			cells[i] = rng.Intn(35) - 17
		}
		x, y := cells[:n], cells[n:2*n]
		x[n-4], x[n-1] = y[2], y[0]+1
		var pop, sum, sx, sy, product, trace, gaps, prev, windows, bright int
		abs := func(x int) int {
			if x < 0 {
				return -x
			}
			return x
		}
		for i, a := range x {
			b := y[i]
			if a*a+b*b <= 257 {
				pop++
			}
			if b < 3 || a == 5 {
				sum += a
			}
			sx += a
			sy += b
			product += a * b
			if abs(a-prev) >= 8 {
				trace++
			}
			if a < prev {
				trace += 2
			}
			prev = a
			if i >= 3 && x[i-3] == y[2] && a != y[0] {
				gaps++
			}
		}
		for r := 0; r < 4; r++ {
			for c := 0; c < n-2; c++ {
				k := r*n + c
				// Check each window directly, independent of the two passes
				// in the source and the shared plane descriptors in the IR.
				total := 0
				for dy := 0; dy < 3; dy++ {
					for dx := 0; dx < 3; dx++ {
						total += 17 + cells[k+dy*n+dx]
					}
				}
				if total >= 155 {
					bright++
				}
				diff := func(i int) int { return cells[i] + cells[i+n*2] - 2*cells[i+n] }
				if abs(diff(k)+diff(k+2)-2*diff(k+1)) > 20 {
					windows++
				}
			}
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d\n%d\n%d\n%d", pop, sum, (n+5)*product-sx*sy, trace, gaps, windows, bright)
		var row strings.Builder
		fmt.Fprint(&row, n)
		for _, v := range cells {
			fmt.Fprintf(&row, " %d", v)
		}
		for _, exe := range exes {
			env.success(t, exe, row.String()+"\n", want)
		}
	}
	// A later crop does not remove a fault in an earlier map. A
	// successful final sum does not imply its intermediate sums fit.
	src = env.write(t, `
Crop x ←
    v ← x ∷ i32[·]
    doubled ← 2i32 × v
    middle ← 1 ↓ ¯1 ↓ doubled
    ≢ ⍸ 0i32 < middle + (2 ↓ v) + ¯2 ↓ v
Fold x ←
    v ← x ∷ i32[·]
    +/ v[v ≠ 7i32]
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Crop v
⎕ std.io.console.Print Fold v
`)
	checkPlan(t, env.compiler(t, "explain", src, "--ir"), exactly(2, " = hp_try_statistics "))
	ref := env.build(t, src, "baseline", "--no-opt")
	exe := env.build(t, src, "fast")
	for _, row := range []string{"2147483647 0 0 0 0 0 0 0 0 0 0", "0 0 0 0 0 0 0 0 0 0 -2147483648", "700000000 0 0 700000000 0 0 700000000 0 0 700000000 0 0 -700000000"} {
		a, b := env.invoke(t, ref, row+"\n", 1)
		x, y := env.invoke(t, exe, row+"\n", 1)
		requireText(t, y, "overflow")
		if x != a || y != b {
			t.Fatalf("fault changed for %s\n%q %q\n%q %q", row, x, y, a, b)
		}
	}
}
