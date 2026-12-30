package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestGenerated(t *testing.T) {
	t.Run("guards", testGeneratedBranches)
	t.Run("arithmetic", testGeneratedArithmetic)
}

// Short branches skip a single guard. Long branches return to a common
// epilogue past hundreds of guards, each returning a different wide value.
func testGeneratedBranches(t *testing.T) {
	const arms = 347
	rng := rand.New(rand.NewSource(440162))
	var body strings.Builder
	body.WriteString("Choose n∷ℤ ←\n")
	want := make([]string, arms+3)
	limit := new(big.Int).Lsh(big.NewInt(1), 131)
	center := new(big.Int).Rsh(new(big.Int).Set(limit), 1)
	for _, i := range rng.Perm(arms) {
		n := new(big.Int).Rand(rng, limit)
		want[i] = n.Sub(n, center).String()
		fmt.Fprintf(&body, "    n = %d : %s\n", i, strings.Replace(want[i], "-", "¯", 1))
	}
	for i := arms; i < len(want); i++ {
		want[i] = "412"
	}
	fmt.Fprintf(&body, "    412\n\n⎕ std.io.console.Print Choose¨ ⍳ %d\n", len(want))
	env := installed(t)
	app := env.write(t, body.String())
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("guards%d", i), opts...)
		env.success(t, exe, "", "["+strings.Join(want, " ")+"]")
	}
}

type arithmeticSample struct {
	expr  string
	cells []float64
}
type expressionSource struct {
	rng    *rand.Rand
	width  int
	inputs [2]arithmeticSample
}

func (g *expressionSource) rounded(value float64) float64 {
	if g.width == 32 {
		return float64(float32(value))
	}
	return value
}
func (g *expressionSource) literal(value float64) string {
	digits := 17
	if g.width == 32 {
		digits = 9
	}
	raw := strconv.FormatFloat(value, 'g', digits, g.width)
	return strings.NewReplacer("e+", "e", "-", "¯").Replace(raw) + "f" + strconv.Itoa(g.width)
}
func (g *expressionSource) strand(xs []float64) string {
	terms := make([]string, len(xs))
	for i, x := range xs {
		terms[i] = g.literal(x)
	}
	return strings.Join(terms, "‿")
}
func (g *expressionSource) compute(depth int) arithmeticSample {
	if depth == 0 || g.rng.Intn(6) == 0 {
		return g.inputs[g.rng.Intn(2)]
	}
	op := []string{"+", "-", "×", "÷", "√", "∣", "neg", "twice", "square"}[g.rng.Intn(9)]
	left := g.compute(depth - 1)
	var right arithmeticSample
	var formula string
	switch op {
	case "√":
		formula = "√ ∣ " + left.expr
	case "∣":
		formula = "∣ " + left.expr
	case "neg":
		formula = "- " + left.expr
	case "twice":
		formula = left.expr + " + " + left.expr
	case "square":
		formula = "×⍨ " + left.expr
	default:
		right = g.compute(depth - 1)
		if op == "÷" {
			right.expr = "(" + g.literal(1) + " + ∣ " + right.expr + ")"
		}
		formula = left.expr + " " + op + " " + right.expr
	}
	out := arithmeticSample{"(" + formula + ")", make([]float64, len(left.cells))}
	for i, x := range left.cells {
		var v float64
		switch op {
		case "√":
			v = math.Sqrt(math.Abs(x))
		case "∣":
			v = math.Abs(x)
		case "neg":
			v = -x
		case "twice":
			v = x + x
		case "square":
			v = x * x
		case "+":
			v = x + right.cells[i]
		case "-":
			v = x - right.cells[i]
		case "×":
			v = x * right.cells[i]
		case "÷":
			v = x / g.rounded(1+math.Abs(right.cells[i]))
		}
		out.cells[i] = g.rounded(v)
	}
	return out
}

func (g *expressionSource) suite(body *strings.Builder, count int) {
	name := fmt.Sprintf("f%d", g.width)
	for j, input := range []string{"a", "b"} {
		values := make([]float64, 67)
		for i := range values {
			values[i] = g.rounded(float64(g.rng.Intn(193)-96) / float64(31-2*j))
		}
		g.inputs[j] = arithmeticSample{input, values}
		fmt.Fprintf(body, "%s%s ← %s\n", input, name, g.strand(values))
	}
	seen := map[string]bool{}
	for len(seen) < count {
		sample := g.compute(3 + g.rng.Intn(4))
		s := sample.expr
		if seen[s] || len([]rune(s)) >= 280 || !strings.Contains(s, "a") || !strings.Contains(s, "b") {
			continue
		}
		finite := true
		for _, v := range sample.cells {
			if math.IsNaN(v) || math.IsInf(v, 0) {
				finite = false
				break
			}
		}
		if !finite {
			continue
		}
		i := len(seen)
		seen[s] = true
		fmt.Fprintf(body, `a∷%[1]s Trial%[1]s%[2]d b∷%[1]s ← %[3]s
"%[1]s case %[2]d" ⊨
    a ← a%[1]s
    b ← b%[1]s
    expected ← %[4]s
    (a Trial%[1]s%[2]d b) ≡ expected
    %[3]s ≡ expected
`, name, i, s, g.strand(sample.cells))
	}
}

func testGeneratedArithmetic(t *testing.T) {
	const count = 32
	var body strings.Builder
	src := expressionSource{rng: rand.New(rand.NewSource(415141))}
	for _, width := range []int{32, 64} {
		src.width = width
		src.suite(&body, count)
	}
	env := installed(t)
	app := env.write(t, body.String())
	for _, opts := range [][]string{nil, {"--max256"}, {"--sse2"}, {"--scalar"}, {"--no-opt"}} {
		t.Run(strings.Join(append([]string{"equations"}, opts...), ""), func(t *testing.T) {
			defer func() {
				if t.Failed() {
					t.Logf("reproduce with arithmetic seed 415141, options %v", opts)
				}
			}()
			env.test(t, app, 2*count, opts...)
		})
	}
}
