package app

import (
	"fmt"
	"math/big"
	"math/rand"
	"strings"
	"testing"
)

func productInputs(rng *rand.Rand, n int, limit *big.Int, inclusive bool) []big.Int {
	span := new(big.Int).Lsh(limit, 1)
	if inclusive {
		span.Add(span, big.NewInt(1))
	}
	data := make([]big.Int, n)
	for i := range data {
		data[i].Rand(rng, span)
		data[i].Sub(&data[i], limit)
	}
	return data
}

func productLiteral(v *big.Int) string {
	return strings.Replace(v.String(), "-", "¯", 1)
}
func productStrand(values []big.Int, kind string) string {
	var out strings.Builder
	for i := range values {
		if i != 0 {
			out.WriteString("‿")
		}
		out.WriteString(productLiteral(&values[i]))
		out.WriteString(kind)
	}
	return out.String()
}

func matrixCase(out *strings.Builder, rng *rand.Rand, kind string, m, k, n int, limit *big.Int) {
	rows := func(data []big.Int, width int) string {
		parts := make([]string, len(data)/width)
		for i := range parts {
			parts[i] = productStrand(data[i*width:(i+1)*width], kind)
		}
		return "[" + strings.Join(parts, " ⋄ ") + "]"
	}
	x := productInputs(rng, m*k, limit, true)
	y := productInputs(rng, k*n, limit, true)
	z := make([]big.Int, m*n)
	var product big.Int
	for i := range m {
		for j := range n {
			v := &z[i*n+j]
			for p := range k {
				product.Mul(&x[i*k+p], &y[p*n+j])
				v.Add(v, &product)
			}
		}
	}
	label := kind
	if label == "" {
		label = "integer"
	}
	fmt.Fprintf(out, `"%s %d × %d × %d limit %s" ⊨
    x ← %s
    y ← %s
    (x +.× y) ≡ %s
`, label, m, k, n, limit, rows(x, k), rows(y, n), rows(z, n))
}

func dotCase(out *strings.Builder, rng *rand.Rand, bits uint) {
	dot := func(a, b []big.Int, reverse bool) string {
		var sum, product big.Int
		for i := range a {
			j := i
			if reverse {
				j = len(b) - 1 - i
			}
			product.Mul(&a[i], &b[j])
			sum.Add(&sum, &product)
		}
		return productLiteral(&sum)
	}
	limit := new(big.Int).Lsh(big.NewInt(1), bits)
	x := productInputs(rng, 97, limit, false)
	y := productInputs(rng, 97, limit, false)
	z, back := dot(x, y, false), dot(x, y, true)
	fmt.Fprintf(out, `"%d bit magnitudes" ⊨
    x ← %s
    y ← %s
    (+/ x × y) ≡ %s
    (+/₂ ×⍨ x) ≡ %s
    (+/ x × ⌽ y) ≡ %s
    (+/₂ (⌽ y) × x) ≡ %s
    (x +.× ⌽ x) ≡ %s
    ((⌽ x) +.× ⌽ y) ≡ %s
`, bits, productStrand(x, ""), productStrand(y, ""), z, dot(x, x, false), back, back, dot(x, x, true), z)
}

func TestProducts(t *testing.T) {
	rng := rand.New(rand.NewSource(984551))
	var out strings.Builder
	inner := []int{4, 5, 8, 11, 15, 16, 31, 32, 33}
	for _, kind := range []string{"i32", ""} {
		for i, n := range []int{4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 47, 63, 64, 65, 66, 79, 80, 81, 127, 128, 129} {
			matrixCase(&out, rng, kind, 3+i%9, inner[i%9], n, big.NewInt(3071))
		}
		matrixCase(&out, rng, kind, 8, 3, 33, big.NewInt(45))
	}
	for _, bits := range []uint{16, 30, 31, 32, 41, 63, 64, 65, 127, 255} {
		dotCase(&out, rng, bits)
		limit := new(big.Int).Lsh(big.NewInt(1), bits)
		matrixCase(&out, rng, "", 7, 8, 13, limit.Sub(limit, big.NewInt(1)))
	}
	env := installed(t)
	path := env.write(t, out.String())
	plan := run(t, "explain", path, "--tests", "--ir")
	checkPlan(t, plan, exactly(55, "hp_bounded_matrix"), atLeast(20, "hp_integer_products"),
		exactly(20, "hp_reverse_products"), exactly(10, "hp_reverse_contract"),
		exactly(10, "exact dot without 2 reversals"))
	for _, flags := range cpuModes {
		if len(flags) > 0 && flags[0] == "--no-opt" {
			flags = []string{"--no-opt", "--scalar"}
		}
		env.test(t, path, 66, flags...)
		t.Logf("%v verified 66 exact product groups", flags)
	}
	for _, c := range []struct{ expr, reason string }{
		{"+/ a × ⌽ b", "frames do not agree"},
		{"+/₂ (⌽ a) × b", "frames do not agree"},
		{"a +.× ⌽ b", "contraction axes do not agree"},
		{"+/@missing a × ⌽ a", "missing axis missing"},
	} {
		path := source(t, "a ← 1‿3‿¯4\nb ← 4‿2\nv ← "+c.expr+"\n")
		var saved string
		for _, flags := range bothModes {
			reply := command{exit: 1}.execute(t, tool(t), append([]string{"run", path}, flags...)...)
			if len(reply.stdout) > 0 {
				t.Fatalf("%s produced output before failure\n%s", c.expr, reply.stdout)
			}
			err := string(reply.stderr)
			requireText(t, err, c.reason)
			if saved != "" && saved != err {
				t.Fatalf("%s diagnostics differ\n%s\n%s", c.expr, saved, err)
			}
			saved = err
		}
	}
}
