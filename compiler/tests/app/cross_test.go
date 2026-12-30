package app

import (
	"fmt"
	"math"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func (g *expressionSource) distances(out *strings.Builder) {
	kind := "f" + strconv.Itoa(g.width)
	fmt.Fprintf(out, "n∷ℤ Move%[1]s x∷%[1]s[·] ← (+/)⌺(n) x\n", kind)
	widths := []int{1, 2, 3, 4, 9, 16, 31, 64, 65, 129}
	for i, n := range []int{1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 66, 79, 95, 96, 123, 127, 128, 129, 257} {
		width := widths[i%len(widths)]
		values := g.samples(n+width-1, -2048, 2048, 79, false)
		x := g.samples(9+i%9, -2048, 2048, 61, false)
		y := values[:n]
		window, square := make([]float64, n), make([]float64, n)
		subtract, add := make([]float64, n), make([]float64, n)
		s, d, u := make([]float64, len(x)), make([]float64, len(x)), make([]float64, len(x))
		for j, b := range y {
			window[j] = g.total(values[j : j+width])
			for k, a := range x {
				v := g.rounded(a - b)
				s[k], d[k], u[k] = g.product(v, v), g.rounded(b-a), g.rounded(a+b)
			}
			square[j], subtract[j], add[j] = g.total(s), g.total(d), g.total(u)
		}
		fmt.Fprintf(out, "\"%s count %d\" ⊨\n    values ← %s\n    x ← %s\n    y ← %s\n", kind, n, g.vector(values), g.vector(x), g.vector(y))
		fmt.Fprintf(out, "    (%[1]d Move%[2]s values) ≡ %[3]s\n    ((+/)⌺%[1]d values) ≡ %[3]s\n", width, kind, g.vector(window))
		fmt.Fprintf(out, "    (+/ ×⍨ x -⌜ y) ≡ %s\n    (+/@1 y -⌜ x) ≡ %s\n    (+/ x +⌜ y) ≡ %s\n", g.vector(square), g.vector(subtract), g.vector(add))
	}
}

func (g *expressionSource) projectedRows(out *strings.Builder) {
	kind := "f" + strconv.Itoa(g.width)
	data := func(n int) []float64 { return g.samples(n, -2048, 2048, 79, false) }
	for _, n := range []int{1, 2, 7, 8, 15, 16, 17, 31, 32, 63, 64, 65, 191} {
		x, y, z := data(6*n), data(2*n), data(3)
		expected, sums := make([]float64, len(x)), make([]float64, 6)
		for i, v := range x {
			expected[i] = g.rounded(y[i/(3*n)*n+i%n] - g.product(v, z[(i/n)%3]))
		}
		for i := range sums {
			sums[i] = g.total(expected[i*n : (i+1)*n])
		}
		fmt.Fprintf(out, "\"%s projection %d\" ⊨\n", kind, n)
		fmt.Fprintf(out, "    x ← ((2‿3‿%[1]d ⍴ %[2]s) ∷ %[3]s[2,3,%[1]d])@[b,r,c]\n", n, g.vector(x), kind)
		fmt.Fprintf(out, "    y ← ((2‿%[1]d ⍴ %[2]s) ∷ %[3]s[2,%[1]d])@[b,c]\n", n, g.vector(y), kind)
		fmt.Fprintf(out, "    z ← (%s)@[r]\n    (y - x × z) ≡ (2‿3‿%d ⍴ %s)@[b,r,c]\n    (+/@c y - x × z) ≡ (2‿3 ⍴ %s)@[b,r]\n", g.vector(z), n, g.vector(expected), g.vector(sums))
	}
	// Short rows can start partway through a worker's scratch block.
	for _, size := range [][2]int{{1, 513}, {2, 257}, {3, 173}, {4, 131}, {5, 107}, {7, 75}, {8, 73}, {9, 63}, {15, 39}, {16, 37}, {17, 35}, {3, 31}, {3, 32}, {3, 33}} {
		n, m := size[0], size[1]
		x, y, z := data(n*m), data(m), data(n)
		fmt.Fprintf(out, "\"%s short projection %d rows of %d\" ⊨\n", kind, m, n)
		fmt.Fprintf(out, "    x ← ((%[1]d‿%[2]d ⍴ %[3]s) ∷ %[4]s[%[1]d,%[2]d])@[row,col]\n", m, n, g.vector(x), kind)
		fmt.Fprintf(out, "    s ← (%s)@[row]\n    b ← (%s)@[col]\n    c ← +/ [%s]\n", g.vector(y), g.vector(z), g.literal(-2))
		expected := make([]float64, len(x))
		for _, op := range []struct {
			expr string
			term func(a, s, b float64) float64
		}{
			{"s - x", func(a, s, b float64) float64 { return s - a }},
			{"b + x", func(a, s, b float64) float64 { return b + a }},
			{"(x - b) × s", func(a, s, b float64) float64 { return g.rounded(a-b) * s }},
			{"x - s × c", func(a, s, b float64) float64 { return a - g.product(s, -2) }},
			{"b + x × s", func(a, s, b float64) float64 { return b + g.product(a, s) }},
		} {
			for j, v := range x {
				expected[j] = g.rounded(op.term(v, y[j/n], z[j%n]))
			}
			fmt.Fprintf(out, "    (%s) ≡ (%d‿%d ⍴ %s)@[row,col]\n", op.expr, m, n, g.vector(expected))
			if n == 1 {
				fmt.Fprintf(out, "    (+/@col %s) ≡ (%s)@[row]\n", op.expr, g.vector(expected))
			}
		}
		for j, v := range x {
			expected[j] = g.product(g.rounded(v+1), y[j/n])
		}
		fmt.Fprintf(out, "    t ← (%s + x) ∷ %s[row:%d,col:%d]\n    (s × t) ≡ (%d‿%d ⍴ %s)@[row,col]\n", g.literal(1), kind, m, n, m, n, g.vector(expected))
	}
}

// The same weights repeat across tiles, including the incomplete final tile.
func (g *expressionSource) repeatedRows(out *strings.Builder) {
	kind := "f" + strconv.Itoa(g.width)
	const m = 33
	for _, n := range []int{1, 7, 8, 15, 16, 17, 33, 65} {
		x := g.samples(n*m, -2048, 2048, 61, true)
		weights := g.samples(n, -2048, 2048, 79, true)
		fmt.Fprintf(out, "\"%s repeated row weights %d\" ⊨\n", kind, n)
		fmt.Fprintf(out, "    x ← ((%[1]d‿%[2]d ⍴ %[3]s) ∷ %[4]s[%[1]d,%[2]d])@[row,col]\n    w ← (%[5]s)@[col]\n", m, n, g.vector(x), kind, g.vector(weights))
		expected, row := make([]float64, m), make([]float64, n)
		for _, op := range []struct {
			expr string
			term func(x, y float64) float64
		}{
			{"x ÷ w", func(x, y float64) float64 { return x / y }},
			{"w ÷ x", func(x, y float64) float64 { return y / x }},
			{"x × w", g.product},
			{"w - x", func(x, y float64) float64 { return y - x }},
			{"×⍨ x - w", func(x, y float64) float64 { d := g.rounded(x - y); return g.product(d, d) }},
			{"×⍨ w + x", func(x, y float64) float64 { d := g.rounded(y + x); return g.product(d, d) }},
		} {
			for i := range expected {
				for j, y := range weights {
					row[j] = g.rounded(op.term(x[i*n+j], y))
				}
				expected[i] = g.total(row)
			}
			fmt.Fprintf(out, "    (+/@col %s) ≡ (%s)@[row]\n", op.expr, g.vector(expected))
		}
	}
}

func outerComparisons(out *strings.Builder) {
	rng := rand.New(rand.NewSource(74151))
	pool := []float64{0, 1, -1, 2, math.NaN(), math.Copysign(0, -1), 4}
	data := func(n int) []float64 {
		a := make([]float64, n)
		for i := range a {
			a[i] = pool[rng.Intn(len(pool))]
		}
		return a
	}
	for _, n := range []int{1, 5, 16, 17, 64, 129} {
		for _, pred := range maskPredicates {
			x, y := data(n), data(n)
			fmt.Fprintf(out, "\"%s count %d\" ⊨\n    nan ← 0f64 ÷ 0f64\n    a ← %s\n    b ← %s\n", pred.glyph, n, maskStrand("f64", x), maskStrand("f64", y))
			for axis := 0; axis < 2; axis++ {
				counts := make([]int, n)
				for i, a := range x {
					for j, b := range y {
						if pred.matches(a, b) {
							if axis == 0 {
								counts[j]++
							} else {
								counts[i]++
							}
						}
					}
				}
				for k, fold := range []string{"∨", "∧", "⊻"} {
					cells := make([]string, n)
					for i, c := range counts {
						cells[i] = strconv.FormatBool([3]bool{c != 0, c == n, c%2 == 1}[k])
					}
					want := strings.Join(cells, "‿")
					if n == 1 {
						want = "[" + want + "]"
					}
					fmt.Fprintf(out, "    (%s/@%d a %s⌜ b) ≡ %s\n", fold, axis, pred.glyph, want)
				}
			}
		}
	}
}

func TestCross(t *testing.T) {
	env := installed(t)
	var out strings.Builder
	for _, width := range []int{32, 64} {
		g := expressionSource{width: width, rng: rand.New(rand.NewSource(1837))}
		g.distances(&out)
		g.projectedRows(&out)
		g.repeatedRows(&out)
	}
	outerComparisons(&out)
	app := env.write(t, out.String())
	for _, flags := range cpuModes {
		env.test(t, app, 154, flags...)
	}
	env.test(t, app, 154, "--no-opt", "--scalar")
	t.Logf("154 groups, %d window, projection, outer and comparison assertions", strings.Count(out.String(), " ≡ "))
}
