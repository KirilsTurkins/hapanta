package app

import (
	"fmt"
	"math"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

type maskPredicate struct {
	glyph   string
	matches func(float64, float64) bool
}

var maskPredicates = []maskPredicate{
	{"=", func(a, b float64) bool { return a == b }},
	{"≠", func(a, b float64) bool { return a != b }},
	{"<", func(a, b float64) bool { return a < b }},
	{"≤", func(a, b float64) bool { return a <= b }},
	{">", func(a, b float64) bool { return a > b }},
	{"≥", func(a, b float64) bool { return a >= b }},
}

func (p maskPredicate) operand(kind string, value float64, swap bool) (string, func(float64) bool) {
	c := maskCell(kind, value)
	if swap {
		return c + " " + p.glyph + " x", func(x float64) bool { return p.matches(value, x) }
	}
	return "x " + p.glyph + " " + c, func(x float64) bool { return p.matches(x, value) }
}

func maskCell(kind string, v float64) string {
	if math.IsNaN(v) {
		return "nan"
	}
	return strings.Replace(strconv.FormatFloat(v, 'f', -1, 64), "-", "¯", 1) + kind
}

func maskStrand(kind string, values []float64) string {
	if len(values) == 0 {
		return "([] ∷ " + kind + "[0])"
	}
	if len(values) == 1 {
		return "[" + maskCell(kind, values[0]) + "]"
	}
	terms := make([]string, len(values))
	for i, x := range values {
		terms[i] = maskCell(kind, x)
	}
	return strings.Join(terms, "‿")
}
func maskPositions(values []int) string {
	if len(values) == 0 {
		return "([] ∷ ℤ[0])"
	}
	return ordinalStrand(values)
}

func maskQuantifiers(out *strings.Builder, mask string, n, count int) {
	fmt.Fprintf(out, "    (∨/ %s) ≡ %t\n    (∧/ %s) ≡ %t\n", mask, count != 0, mask, count == n)
	if n != 0 {
		fmt.Fprintf(out, "    (⊻/ %s) ≡ %t\n", mask, count%2 == 1)
	}
}

// All finite values here are small integers, so both floating widths have
// exact intermediate sums. Keep the two evaluation orders for signed zero.
func maskSums(out *strings.Builder, kind, mask string, kept []float64) {
	var sum float64
	for i, v := range kept {
		if i == 0 {
			sum = v
		} else {
			sum += v
		}
		if kind == "i32" && (sum < math.MinInt32 || sum > math.MaxInt32) {
			return
		}
	}
	fmt.Fprintf(out, "    (+/ x[%s]) ≡ %s\n", mask, maskCell(kind, sum))
	if kind == "i32" {
		return
	}
	for len(kept) > 1 {
		for j := 0; j < len(kept); j += 2 {
			v := kept[j]
			if j+1 < len(kept) {
				v += kept[j+1]
			}
			kept[j/2] = v
		}
		kept = kept[:(len(kept)+1)/2]
	}
	if len(kept) > 0 {
		sum = kept[0]
	}
	fmt.Fprintf(out, "    (+/₂ x[%s]) ≡ %s\n", mask, maskCell(kind, sum))
}

func maskCases(out *strings.Builder, kind string) {
	rng := rand.New(rand.NewSource(389912))
	i := 0
	for _, a := range maskPredicates {
		for _, b := range maskPredicates {
			for _, logic := range []struct {
				glyph   string
				combine func(bool, bool) bool
			}{{"∧", func(x, y bool) bool { return x && y }}, {"∨", func(x, y bool) bool { return x || y }}, {"⊻", func(x, y bool) bool { return x != y }}} {
				fmt.Fprintf(out, "%q ⊨\n", kind+" masks "+a.glyph+" "+logic.glyph+" "+b.glyph)
				x := make([]float64, 16+i%17)
				for j := range x {
					x[j] = float64(rng.Intn(11) - 5)
				}
				x[1], x[2] = -1, 3
				if kind == "i32" {
					x[0], x[len(x)-1] = math.MinInt32, math.MaxInt32
				} else {
					fmt.Fprintf(out, "    nan ← 0%s ÷ 0%s\n", kind, kind)
					x[0], x[4], x[len(x)-1] = math.NaN(), math.Copysign(0, -1), math.NaN()
				}
				lhs, f := a.operand(kind, -1, i&1 != 0)
				rhs, g := b.operand(kind, 3, i&2 != 0)
				mask := "(" + lhs + ") " + logic.glyph + " " + rhs
				var kept []float64
				var pos []int
				for j, v := range x {
					if logic.combine(f(v), g(v)) {
						kept = append(kept, v)
						pos = append(pos, j)
					}
				}
				fmt.Fprintf(out, "    x ← %s\n    x[%s] ≡ %s\n", maskStrand(kind, x), mask, maskStrand(kind, kept))
				fmt.Fprintf(out, "    (≢ ⍸ %s) ≡ %d\n    (⍸ %s) ≡ %s\n", mask, len(kept), mask, maskPositions(pos))
				maskQuantifiers(out, mask, len(x), len(kept))
				maskSums(out, kind, mask, kept)
				i++
			}
		}
	}
}

func TestMasks(t *testing.T) {
	var out strings.Builder
	for _, kind := range []string{"i32", "f32", "f64"} {
		maskCases(&out, kind)
	}
	env := installed(t)
	path := env.write(t, out.String())
	for _, flags := range cpuModes {
		env.test(t, path, 324, flags...)
		t.Logf("%v verified 324 combinations and %d assertions", flags, strings.Count(out.String(), " ≡ "))
	}
}

func selectedColumn(out *strings.Builder, kind, mask string, selected []float64) {
	var sum float64
	for _, v := range selected {
		sum += v
	}
	fmt.Fprintf(out, "    y[%s] ≡ %s\n    (≢ y[%s]) ≡ %d\n    (+/ y[%s]) ≡ %s\n",
		mask, maskStrand(kind, selected), mask, len(selected), mask, maskCell(kind, sum))
}

func matchesProgram() string {
	rng := rand.New(rand.NewSource(551931))
	kinds := []string{"f32", "i32", "f64"}
	var out strings.Builder
	for k, kind := range kinds {
		for i, n := range []int{0, 1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 68, 95, 127, 128, 129, 257} {
			other := kinds[(k+i)%len(kinds)]
			fmt.Fprintf(&out, "\"%s to %s, n=%d\" ⊨\n", kind, other, n)
			x, y := make([]float64, n), make([]float64, n)
			for j := range x {
				x[j], y[j] = float64(rng.Intn(15)-7), float64(rng.Intn(81)-40)
			}
			if kind != "i32" {
				fmt.Fprintf(&out, "    nan ← 0%s ÷ 0%s\n", kind, kind)
				if n > 0 {
					x[0] = math.NaN()
				}
				if n >= 17 {
					x[n-2] = math.Copysign(0, -1)
				}
			} else if n > 2 {
				x[0], x[n-1] = math.MinInt32, math.MaxInt32
			}
			test, f := maskPredicates[i%6].operand(kind, 2, i%4 >= 2)
			var pos, both, kept []int
			var chosen, picked []float64
			for j, a := range x {
				b := y[j]
				if f(a) {
					pos = append(pos, j)
					chosen = append(chosen, b)
				}
				yes := a >= -2
				if yes && a < 5 {
					both = append(both, j)
				}
				if (yes && b < 7) != (!yes || b == 8) {
					kept = append(kept, j)
					picked = append(picked, b)
				}
			}
			fmt.Fprintf(&out, "    x ← %s\n    y ← %s\n", maskStrand(kind, x), maskStrand(other, y))
			fmt.Fprintf(&out, "    (⍸ %s) ≡ %s\n    (⍸ (x ≥ ¯2%s) ∧ x < 5%s) ≡ %s\n", test, maskPositions(pos), kind, kind, maskPositions(both))
			selectedColumn(&out, other, test, chosen)
			for _, take := range []int{min(n/2, len(pos)), -min(5, len(pos))} {
				var edge []int
				if take >= 0 {
					edge = pos[:take]
				} else {
					edge = pos[len(pos)+take:]
				}
				fmt.Fprintf(&out, "    (%s ↑ ⍸ %s) ≡ %s\n", maskCell("", float64(take)), test, maskPositions(edge))
			}
			fmt.Fprintf(&out, `    yes ← x ≥ ¯2%s
    low ← y < 7%s
    mask ← (yes ∧ low) ⊻ (¬ yes) ∨ y = 8%s
    (⍸ mask) ≡ %s
    (≢ ⍸ mask) ≡ %d
`, kind, other, other, maskPositions(kept), len(kept))
			selectedColumn(&out, other, "mask", picked)
			maskQuantifiers(&out, "mask", n, len(kept))
		}
	}
	out.WriteString(`"Signed zeros and a full matching block" ⊨
    x ← ([131] ▽ [1i32]) ∷ i32[131]
    y ← ([131] ▽ [¯0f64]) ∷ f64[131]
    (⍸ x > 0i32) ≡ ⍳ 131
    y[x > 0i32] ≡ y
    (+/ y[x > 0i32]) ≡ ¯0f64
    (¯2 ↑ ⍸ x > 0i32) ≡ 129‿130
`)
	return out.String()
}

func TestMatches(t *testing.T) {
	env := installed(t)
	body := matchesProgram()
	path := env.write(t, body)
	plan := run(t, "explain", path, "--tests", "--ir")
	requireText(t, plan, "hp_pick_filter_", "hp_pick_count_", "hp_pick_sum_", "hp_indices_",
		"hp_bounds_indices_", "hp_slice_indices_", "hp_bitmap_build_",
		"hp_bitmap_sum", "hp_bitmap_xor", "hp_bitmap_not", "hp_bitmap_filter")
	faults := save(t, filepath.Join(env.work, "conditions.hap"), `"length" Check x∷i32[·] ←
    y ← 1f64‿2f64
    +/ y[x > 0i32]
"axis" Check x∷i32[·] ←
    y ← (1f64‿2f64‿3f64)@[other]
    ≢ y[(x@[key]) > 0i32]
"sum" Check x∷i32[·] ←
    y ← 2147483647i32‿0i32‿1i32
    +/ y[x > 0i32]
"take" Check x∷i32[·] ← 4 ↑ ⍸ x > 0i32
"columns" Check x∷i32[·] ←
    y ← 1f64‿2f64
    ≢ ⍸ (x > 0i32) ∧ y > 0f64
"bitsum" Check x∷i32[·] ←
    y ← 2147483647i32‿0i32‿1i32
    mask ← (x > 0i32) ∧ y ≥ 0i32
    +/ y[mask]
"labelled" Check x∷i32[·] ←
    y ← (1f64‿2f64‿3f64)@[other]
    ≢ y[((x@[id]) > 0i32) ∧ (x@[id]) ≤ 3i32]
args ← ⎕ std.app.process.Arguments ⟨⟩
xs ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print args[0] Check xs
`)
	mismatch := save(t, filepath.Join(env.work, "mismatch.hap"), `Check x∷i32[·] ←
    y ← (1f64‿2f64‿3f64)@[other]
    ∧/ (y > 0f64) ∧ (x@[id]) ≤ 3i32
`)
	saved := map[string]string{}
	check := func(tag string, answer output, parts ...string) {
		t.Helper()
		if len(answer.stdout) != 0 {
			t.Fatalf("%s produced output before fault\n%s", tag, answer.stdout)
		}
		err := string(answer.stderr)
		requireText(t, err, parts...)
		if prev, ok := saved[tag]; ok && prev != err {
			t.Fatalf("diagnostic changed for %s\n%s\n%s", tag, prev, err)
		}
		saved[tag] = err
	}
	for i, flags := range cpuModes {
		env.test(t, path, 67, flags...)
		name := fmt.Sprintf("fault%d", i)
		args := append([]string{"build", mismatch, "--force", "-o", filepath.Join(env.work, executableName(name))}, flags...)
		bad := command{exit: 1}.execute(t, tool(t), args...)
		check("axis-check", bad, "mismatch.hap:3:", "frames do not agree")
		exe := env.build(t, faults, name, flags...)
		for _, c := range []struct {
			tag     string
			line    int
			message string
		}{{"length", 3, "mask does not match"}, {"axis", 6, "mask does not match"},
			{"sum", 9, "overflow at index 1"}, {"take", 10, "count exceeds"},
			{"columns", 13, "frames do not agree"}, {"bitsum", 17, "overflow at index 1"},
			{"labelled", 20, "mask does not match"}} {
			reply := command{exit: 1, stdin: []byte("2 0 1\n")}.execute(t, exe, c.tag)
			check(c.tag, reply, fmt.Sprintf("conditions.hap:%d:", c.line), c.message)
		}
		t.Logf("%v verified %d selection results and %d fault sites", flags, strings.Count(body, " ≡ "), len(saved))
	}
}
