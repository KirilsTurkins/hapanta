package app

import (
	"fmt"
	"math"
	"math/rand"
	"slices"
	"strings"
	"testing"
)

// Use an explicit conversion at each arithmetic step, including for
// binary64. A multiply followed by an add has two rounding points.
func (g *expressionSource) product(x, y float64) float64 {
	return g.rounded(float64(x * y))
}

func (g *expressionSource) vector(values []float64) string {
	raw := g.strand(values)
	if len(values) == 1 {
		return "[" + raw + "]"
	}
	return raw
}

func (g *expressionSource) total(values []float64) float64 {
	s := values[0]
	for _, v := range values[1:] {
		s = g.rounded(s + v)
	}
	return s
}

func (g *expressionSource) pairwise(values []float64) float64 {
	work := slices.Clone(values)
	for n := len(work); n > 1; n = (n + 1) / 2 {
		for i := 0; i < n/2; i++ {
			work[i] = g.rounded(work[2*i] + work[2*i+1])
		}
		if n%2 == 1 {
			work[n/2] = work[n-1]
		}
	}
	return work[0]
}

func (g *expressionSource) samples(n, low, limit int, denominator float64, nonzero bool) []float64 {
	values := make([]float64, n)
	for i := range values {
		x := low + g.rng.Intn(limit-low)
		if nonzero && x == 0 {
			x = 1
		}
		values[i] = g.rounded(float64(x) / denominator)
	}
	return values
}

func (g *expressionSource) combinations(out *strings.Builder) {
	kind := fmt.Sprintf("f%d", g.width)
	fmt.Fprintf(out, "a∷%[1]s Combined%[1]s b∷%[1]s ← (a + b) × (a - b)\n", kind)
	data := func(n int) []float64 { return g.samples(n, -1024, 1025, 29, false) }
	d := math.Ldexp(1, -52)
	if g.width == 32 {
		d = math.Ldexp(1, -23)
	}
	for _, n := range []int{1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 67, 129} {
		a, b, c := data(n), data(n), data(n)
		a[0], b[0], c[0] = -1, 1+d, 1-d
		gain, bias := g.rounded(7.0/5), g.rounded(-5.0/3)
		terms, paired := make([]float64, n), make([]float64, n)
		scaled, shifted := make([]float64, n), make([]float64, n)
		for i, x := range a {
			y, z := b[i], c[i]
			terms[i] = g.rounded(x + g.product(y, z))
			paired[i] = g.rounded(x + g.product(g.rounded(y+z), g.rounded(y-z)))
			scaled[i] = g.rounded(x + g.product(gain, y))
			shifted[i] = g.rounded(bias + g.product(gain, x))
		}
		fmt.Fprintf(out, "\"%s three inputs, width %d\" ⊨\n    a ← %s\n    b ← %s\n    c ← %s\n", kind, n, g.vector(a), g.vector(b), g.vector(c))
		fmt.Fprintf(out, "    gain ← +/ [%s]\n    bias ← +/ [%s]\n", g.literal(gain), g.literal(bias))
		fmt.Fprintf(out, "    (a + b × c) ≡ %s\n    (+/ a + b × c) ≡ %s\n    (+/₂ a + b × c) ≡ %s\n", g.vector(terms), g.literal(g.total(terms)), g.literal(g.pairwise(terms)))
		fmt.Fprintf(out, "    (a + b Combined%s c) ≡ %s\n", kind, g.vector(paired))
		fmt.Fprintf(out, "    (a + gain × b) ≡ %s\n    (+/₂ a + gain × b) ≡ %s\n", g.vector(scaled), g.literal(g.pairwise(scaled)))
		fmt.Fprintf(out, "    (bias + gain × a) ≡ %s\n    (+/ bias + gain × a) ≡ %s\n    (+/₂ bias + gain × a) ≡ %s\n", g.vector(shifted), g.literal(g.total(shifted)), g.literal(g.pairwise(shifted)))
		// The ordinary result at index zero is +0. FMA retains the residual.
		fmt.Fprintf(out, "    (std.math.number.Fma ⟨x: b[0], y: c[0], add: a[0]⟩) ≡ %s\n", g.literal(-d*d))
	}
}

func TestCombinations(t *testing.T) {
	t.Run("order", testCombinationOrder)
	t.Run("rounding", func(t *testing.T) {
		env := installed(t)
		rng := rand.New(rand.NewSource(13803))
		var out strings.Builder
		for _, width := range []int{32, 64} {
			g := expressionSource{width: width, rng: rng}
			g.combinations(&out)
		}
		app := env.write(t, out.String())
		for _, flags := range cpuModes {
			plan := env.test(t, app, 34, flags...)
			if !slices.Contains(flags, "--no-opt") {
				requireText(t, plan, "map three inputs", "fused ordered sum three inputs", "fused pairwise sum three inputs", "three inputs, two scalars")
			}
		}
	})
}

func testCombinationOrder(t *testing.T) {
	env := installed(t)
	src := "compiler/tests/regression/frame_order.hap"
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "hp_dense_three_map_uniform_f32", "hp_dense_project_three_map_uniform_f32", "hp_dense_project_three_rows_uniform_f32")
	images := []string{env.build(t, src, "reference", "--no-opt"), env.build(t, src, "fused")}
	// Reordering a scalar broadcast or a projected matrix in a kernel
	// must leave the original pair of incompatible source frames intact.
	for _, tc := range []struct {
		mode               string
		line               int
		second, last, want string
	}{
		{"uniform", 8, "2 5", "4", "[3] and [2]"},
		{"reuse", 9, "2 5", "4", "[2] and [3]"},
		{"three", 10, "2 5", "4", "[3] and [2]"},
		{"three", 10, "2 5 7", "4", "[3] and [1]"},
		{"named", 11, "2 5", "4 6", "[row:3,col:1] and [row:2,col:1]"},
		{"named", 11, "2 5", "4", "[row:1] and [row:2,col:1]"},
		{"row", 12, "2 5", "4 6 8", "[row:3,col:1] and [row:2,col:1]"},
		{"row", 12, "2 5", "4", "[row:1] and [row:3,col:1]"},
	} {
		input := "1 2 3\n" + tc.second + "\n" + tc.last + "\n"
		var ref string
		for i, exe := range images {
			out, diagnostic := env.invoke(t, exe, input, 1, tc.mode)
			requireText(t, diagnostic, fmt.Sprintf("frame_order.hap:%d:", tc.line), "frames do not agree "+tc.want)
			if out != "" || (i > 0 && diagnostic != ref) {
				t.Fatalf("%s produced %q\n%s\n%s", tc.mode, out, diagnostic, ref)
			}
			ref = diagnostic
		}
	}
	for mode, want := range map[string]string{
		"uniform": "[34 46]", "reuse": "[-2 -6]", "three": "[8 14]",
		"named": "[row:2,col:1] [16 26]", "row": "[row:2] [2 8]",
	} {
		for _, exe := range images {
			out, diagnostic := env.invoke(t, exe, "1 2\n3 4\n5 6\n", 0, mode)
			if diagnostic != "" || strings.TrimSpace(out) != want {
				t.Fatalf("%s got %q with %q, want %q", mode, out, diagnostic, want)
			}
		}
	}
}
