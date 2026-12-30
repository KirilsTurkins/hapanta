package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"strings"
	"testing"
)

// Use ordinary per-element operations for both the arithmetic and
// stateful observations. A single disturbed interior element has to
// disqualify an otherwise regular progression.
const progressionApp = `
Narrow column ← (i32 ⍕ (i64 ⍕ column).packed).packed
Observe d ←
    s Visit i ←
        d.start[i] < s.bound : s
        ⟨bound: d.replace[i], distance: s.distance + 1⟩
    result ← ⟨bound: 0i32, distance: ¯13⟩ Visit/ ⍳ d.n
    (⊥ result.bound) + result.distance
Strict d ←
    s Visit i ←
        d.start[i] ≤ s.bound : s
        ⟨bound: d.replace[i], distance: s.distance + 1⟩
    result ← ⟨bound: 5i32, distance: 23⟩ Visit/ ⍳ d.n
    result.distance
x ← Narrow ⎕ std.io.console.ReadI32 ⟨⟩
y ← Narrow ⎕ std.io.console.ReadI32 ⟨⟩
d ← ⟨start: x, replace: y, n: ≢ x⟩
⎕ std.io.console.Print Observe d
⎕ std.io.console.Print Strict d
⎕ std.io.console.Print ∑ x
⎕ std.io.console.Print ∑ y
⎕ std.io.console.Print x ∑ y
part ← ⟨start: 9 ↓ x, replace: 9 ↓ y, n: (≢ x) - 9⟩
⎕ std.io.console.Print Observe part
⎕ std.io.console.Print Strict part
⎕ std.io.console.Print (9 ↓ x) ∑ (9 ↓ y)
`

func TestProgressions(t *testing.T) {
	env := installed(t)
	src := env.write(t, progressionApp)
	listing := env.compiler(t, "explain", src, "--ir")
	if strings.Count(listing, "unit progressions") < 2 || strings.Count(listing, "direct block cursors") < 2 {
		t.Fatal("missing unit progression plans", listing)
	}
	binaries := []string{env.build(t, src, "native"), env.build(t, src, "ordinary", "--no-opt")}
	rng := rand.New(rand.NewSource(33409))
	type sample struct {
		n                      int
		first, step, next, gap int64
		irregular              int
	}
	cases := []sample{
		{63, 1, 1, 2, 1, 0}, {64, 0, 1, 1, 1, 0}, {65, -19, 1, 7, 1, 0}, {66, -65, 1, 155, 1, 0},
		{79, -79, 1, -17, 1, 0}, {80, -80, 1, 4, 1, 0}, {81, -40, 1, -55, 1, 0}, {83, 3, 1, 7, 1, 0},
		{95, 6, 1, 6, 1, 0}, {96, 7, 1, 5, 1, 0}, {97, 0, 1, 0, 1, 0},
		{128, math.MinInt32, 1, math.MaxInt32 - 200, 1, 0},
		{255, math.MaxInt32 - 254, 1, math.MinInt32, 1, 0},
		{256, 0, 1, math.MaxInt32 - 255, 1, 0}, {257, -127, 1, math.MinInt32, 1, 0},
		{257, math.MinInt32, 1, math.MinInt32, 1, 0},
		{320, math.MaxInt32, 0, math.MaxInt32, 0, 0},
		{513, 193, -2, -667, 3, 0}, {1024, 382405, 251, -23, 3, 0},
		{4097, math.MinInt32, 237, math.MaxInt32, -315, 0},
		{4097, -4200000, 2101, 2789300, -1378, 0},
		{129, -125, 1, 9, 1, 1}, {233, -105, 1, 7, 1, 2},
		// Only the tests are unit progressions. A jumped position can
		// land in the scalar tail, at the end, or far beyond the input.
		{64, math.MinInt32, 1, 9, 0, 0}, {128, math.MaxInt32 - 127, 1, math.MinInt32, 0, 0},
		{96, 0, 1, 92, 0, 0}, {97, 0, 1, 95, 0, 0}, {98, 0, 1, 98, 0, 0},
		{4097, -127, 1, math.MaxInt32, 0, 0}, {4097, -1200, 1, 0, 0, 4},
		// A unit replacement can end on either signed boundary. The
		// block cursor may advance past the last logical replacement.
		{128, math.MaxInt32, 0, math.MaxInt32 - 127, 1, 0},
		{145, 7, 0, math.MinInt32, 1, 0},
		{191, -5, 2, math.MaxInt32 - 190, 1, 3},
		{257, 99, 0, math.MinInt32, 1, 3},
	}
	for i := range 16 {
		cases = append(cases, sample{160 + i, 0, 1, int64(31 - i), 1, 3},
			sample{128 + i, -int64(i), 1, 0, 0, 4})
	}
	for _, tc := range cases {
		x, y := make([]int64, tc.n), make([]int64, tc.n)
		var a, b strings.Builder
		for i := range tc.n {
			x[i] = tc.first + int64(i)*tc.step
			y[i] = tc.next + int64(i)*tc.gap
			switch tc.irregular {
			case 1:
				if i == tc.n-2 {
					x[i] = math.MaxInt32
				}
			case 2:
				if i == tc.n-3 {
					y[i] = math.MinInt32
				}
			case 3:
				x[i] = int64(i + rng.Intn(80) - 40)
			case 4:
				// Alternate forward gaps, backward replacements, and ties.
				y[i] = x[i] + int64(rng.Intn(17)-6)
			}
			fmt.Fprint(&a, x[i], " ")
			fmt.Fprint(&b, y[i], " ")
		}
		var expected []string
		for _, start := range []int{0, 9} {
			var bound, threshold, total, kept int64 = 0, 5, -13, 23
			var sx, sy int64
			var dot, term big.Int
			for i := start; i < tc.n; i++ {
				if x[i] >= bound {
					bound = y[i]
					total++
				}
				if x[i] > threshold {
					threshold = y[i]
					kept++
				}
				sx += x[i]
				sy += y[i]
				dot.Add(&dot, term.Mul(big.NewInt(x[i]), big.NewInt(y[i])))
			}
			expected = append(expected, fmt.Sprint(bound+total), fmt.Sprint(kept))
			if start == 0 {
				expected = append(expected, fmt.Sprint(sx), fmt.Sprint(sy))
			}
			expected = append(expected, dot.String())
		}
		t.Logf("case %+v", tc)
		for _, binary := range binaries {
			env.success(t, binary, a.String()+"\n"+b.String()+"\n", strings.Join(expected, "\n"))
		}
	}
}
