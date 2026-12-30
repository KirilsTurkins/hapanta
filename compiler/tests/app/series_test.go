package app

import (
	"fmt"
	"math/big"
	"math/rand"
	"slices"
	"strconv"
	"strings"
	"testing"
)

func TestSeries(t *testing.T) {
	t.Run("polynomials", testPolynomials)
	t.Run("strides", testStridedSelections)
	t.Run("billion", testBillionSeries)
	t.Run("faults", testSeriesFaults)
}

func signedNumber(n int) string { return strings.Replace(strconv.Itoa(n), "-", "¯", 1) }
func signedVector(ns []int) string {
	if len(ns) == 0 {
		return "([] ∷ ℤ[0])"
	}
	return strings.ReplaceAll(ordinalStrand(ns), "-", "¯")
}
func ratLiteral(q *big.Rat) string { return productLiteral(q.Num()) + "r" + q.Denom().String() }

func sampleExact[T any](items []T, indices []int, literal func(T) string) string {
	out := make([]string, len(indices))
	for j, k := range indices {
		if k < 0 {
			k += len(items)
		}
		out[j] = literal(items[k])
	}
	return strings.Join(out, "‿")
}

// Build the dense values and every prefix independently. Sampling the
// compiler's interpolation nodes here would miss errors between nodes.
func testPolynomials(t *testing.T) {
	rng := rand.New(rand.NewSource(45103))
	var body strings.Builder
	count := 0
	limit := new(big.Int).Exp(big.NewInt(10), big.NewInt(32), nil)
	for degree := 0; degree <= 16; degree++ {
		for variant, n := range []int{0, 1, degree, degree + 1, degree + 2, 59, 201} {
			a, b := rng.Intn(15)-7, rng.Intn(141)-70
			c := big.NewInt(int64(rng.Intn(18) - 9))
			if rng.Intn(2) == 0 {
				c.Rand(rng, factorBig(limit, 2))
				c.Sub(c, limit)
			}
			seed := rng.Intn(2001) - 1000
			values := make([]*big.Int, n)
			prefix := make([]*big.Int, n)
			sum, total := new(big.Int), new(big.Int)
			for x := range values {
				p := new(big.Int).Exp(big.NewInt(int64(a*x+b)), big.NewInt(int64(degree)), nil)
				values[x] = p.Add(p, c)
				sum.Add(sum, values[x])
				prefix[x] = offsetBig(sum, int64(seed))
				total.Add(total, prefix[x])
			}
			count++
			fmt.Fprintf(&body, "\"Power %d length %d variant %d\" ⊨\n    x ← ⍳ %d\n", degree, n, variant, n)
			fmt.Fprintf(&body, "    y ← %s + (%s + %s × x) ⋆ %d\n", productLiteral(c), signedNumber(b), signedNumber(a), degree)
			fmt.Fprintf(&body, "    (+/ y) ≡ %s\n    (%s +/ y) ≡ %s\n    (+/₂ y) ≡ %s\n    (≢ y) ≡ %d\n",
				productLiteral(sum), signedNumber(seed), productLiteral(offsetBig(sum, int64(seed))), productLiteral(sum), n)
			var indices []int
			if n > 0 {
				indices = []int{0, -1, rng.Intn(n), rng.Intn(n) - n, n / 2, 0}
				fmt.Fprintf(&body, "    y[%s] ≡ %s\n", signedVector(indices), sampleExact(values, indices, productLiteral))
			}
			if degree < 16 {
				fmt.Fprintf(&body, "    z ← %s +\\ y\n    (+/ z) ≡ %s\n", signedNumber(seed), productLiteral(total))
				if n > 0 {
					fmt.Fprintf(&body, "    z[%s] ≡ %s\n", signedVector(indices), sampleExact(prefix, indices, productLiteral))
				}
			}

			// Signed slices can be shorter than the polynomial sample.
			d := []int{-41, -7, 3, 11, 101}[rng.Intn(5)]
			reverse := make([]*big.Rat, n)
			acc, folded := big.NewRat(1, 3), new(big.Rat)
			for j := range reverse {
				reverse[j] = new(big.Rat).SetFrac(values[n-1-j], big.NewInt(int64(d)))
				acc.Add(acc, reverse[j])
				folded.Add(folded, acc)
			}
			length := rng.Intn(n + 1)
			take := length
			part := reverse[:length]
			if rng.Intn(2) == 1 {
				take = -length
				part = reverse[n-length:]
			}
			drop := rng.Intn(2*length+1) - length
			if drop >= 0 {
				part = part[drop:]
			} else {
				part = part[:length+drop]
			}
			answer := new(big.Rat)
			for _, x := range part {
				answer.Add(answer, x)
			}
			fmt.Fprintf(&body, "    q ← y ÷ %s\n    a ← %s ↑ ⌽ q\n    b ← %s ↓ a\n", signedNumber(d), signedNumber(take), signedNumber(drop))
			fmt.Fprintf(&body, "    (+/₂ b) ≡ %s\n    (≢ b) ≡ %d\n    (⍴ b) ≡ [%d]\n", ratLiteral(answer), len(part), len(part))
			if m := len(part); m > 0 {
				sample := []int{0, -1, rng.Intn(m), rng.Intn(m) - m}
				fmt.Fprintf(&body, "    b[%s] ≡ %s\n", signedVector(sample), sampleExact(part, sample, ratLiteral))
			}
			if degree < 16 {
				fmt.Fprintf(&body, "    r ← 1r3 +\\ ⌽ q\n    (+/ ⌽ r) ≡ %s\n", ratLiteral(folded))
			}
		}
	}
	checkSeries(t, body.String(), count, exactly(count, "hp_sample_range"), exactly(2*count, "hp_sample_extent"), exactly(count, "hp_sample_take_reversed"))
}

func checkSeries(t *testing.T, body string, count int, checks ...planCheck) {
	t.Helper()
	env := installed(t)
	app := env.write(t, body)
	plan := env.compiler(t, "explain", app, "--tests", "--ir")
	checkPlan(t, plan, append(checks, exactly(0, "hp_iota "))...)
	env.test(t, app, count)
	env.test(t, app, count, "--no-opt", "--scalar")
	t.Logf("%d groups, %d assertions in each mode", count, strings.Count(body, " ≡ "))
}

func testStridedSelections(t *testing.T) {
	data := make([]int, 17)
	for j := range data {
		data[j] = j*j - 50
	}
	var body strings.Builder
	count := 0
	for _, step := range []int{-17, -9, -3, -2, -1, 0, 1, 2, 3, 9, 17} {
		for _, start := range []int{-17, -9, -1, 0, 1, 9, 16} {
			limit := 35
			if step > 0 {
				limit = (len(data)-1-start)/step + 1
			}
			if step < 0 {
				limit = (start+len(data))/(-step) + 1
			}
			sizes := []int{0, 1, limit, max(0, limit-1)}
			slices.Sort(sizes)
			for _, n := range slices.Compact(sizes) {
				values := make([]int, n)
				for j := range values {
					values[j] = data[(start+j*step+len(data))%len(data)]
				}
				reverse := slices.Clone(values)
				slices.Reverse(reverse)
				count++
				fmt.Fprintf(&body, "\"Stride %d from %d over %d positions\" ⊨\n    x ← %s\n", step, start, n, signedVector(data))
				fmt.Fprintf(&body, "    i ← %s + %s × ⍳ %d\n    x[i] ≡ %s\n    x[⌽ i] ≡ %s\n", signedNumber(start), signedNumber(step), n, signedVector(values), signedVector(reverse))
				distance := n / 2
				for _, v := range []struct {
					xs   []int
					name string
				}{{values, "i"}, {reverse, "⌽ i"}} {
					fmt.Fprintf(&body, "    (%d ↑ x[%s]) ≡ %s\n", distance, v.name, signedVector(v.xs[:distance]))
					fmt.Fprintf(&body, "    (%s ↑ x[%s]) ≡ %s\n", signedNumber(-distance), v.name, signedVector(v.xs[n-distance:]))
				}
			}
		}
	}
	checkSeries(t, body.String(), count, exactly(2*count, "hp_sample_gather"), exactly(4*count, "hp_sample_take_rows"))
}

func testBillionSeries(t *testing.T) {
	env := installed(t)
	app := env.write(t, `x ← ⍳ 1000000000
y ← +\ ×⍨ x
⎕ std.io.console.Print y[¯1]
⎕ std.io.console.Print +/ x ⋆ 4
⎕ std.io.console.Print +/ y
⎕ std.io.console.Print ≢ y
⎕ std.io.console.Print +/ x × ⌽ x
⎕ std.io.console.Print +/₂ (¯1234567 ↓ 345 ↓ ⌽ x) ÷ 17
⎕ std.io.console.Print (⌽ y)[¯2]
`)
	// Refuse to start a version that materializes the billion-item range.
	plan := env.compiler(t, "explain", app, "--ir")
	requireText(t, plan, "hp_sample_range", "at most 5 samples")
	excludeText(t, plan, "hp_iota")
	const n int64 = 1000000000
	const lo, hi int64 = 1234567, n - 345
	mul := func(xs ...int64) *big.Int {
		p := big.NewInt(1)
		for _, x := range xs {
			p.Mul(p, big.NewInt(x))
		}
		return p
	}
	square := new(big.Int).Quo(mul(n, n-1, 2*n-1), big.NewInt(6))
	fourth := new(big.Int).Quo(mul(n, n-1, 2*n-1, 3*n*n-3*n-1), big.NewInt(30))
	cube := mul(n*(n-1)/2, n*(n-1)/2)
	sum := new(big.Int).Sub(factorBig(square, n), cube)
	reverse := new(big.Int).Quo(mul(n, n-1, n-2), big.NewInt(6))
	var want []*big.Rat
	for _, v := range []*big.Int{square, fourth, sum, big.NewInt(n), reverse} {
		want = append(want, new(big.Rat).SetInt(v))
	}
	want = append(want, big.NewRat((hi-lo)*(hi-1+lo), 34), big.NewRat(1, 1))
	out := strings.Fields(env.compiler(t, "run", app))
	if len(out) != len(want) {
		t.Fatalf("billion-item series produced %q", out)
	}
	for k, item := range out {
		raw := strings.NewReplacer("r", "/", "¯", "-").Replace(item)
		value, ok := new(big.Rat).SetString(raw)
		if !ok || value.Cmp(want[k]) != 0 {
			t.Fatalf("answer %d got %s, expected %s", k, raw, want[k])
		}
	}
	app = env.write(t, `rows ← [1‿2 ⋄ 3‿4 ⋄ 5‿6]
positions ← ¯1 + 0 × ⍳ 1000000000
⎕ std.io.console.Print +/ +/ ¯3 ↑ rows[positions]
`)
	plan = env.compiler(t, "explain", app, "--ir")
	requireText(t, plan, "hp_sample_take_rows", "hp_borrow_take")
	excludeText(t, plan, "hp_iota ")
	checkLines(t, env.compiler(t, "run", app), []string{"33"})
}

func testSeriesFaults(t *testing.T) {
	env := installed(t)
	errors := []faultCase{
		{"x ← 1‿2‿3\nv ← 0 ↑ x[0‿1‿9]\n", "index 9 outside axis of length 3"},
		{"x ← 1‿2‿3\nv ← ¯1 ↑ x[¯4‿1‿2]\n", "index -1 outside axis of length 3"},
		{"x ← 1‿2‿3\nv ← 1 ↑ x[2 + ⍳ 2]\n", "index 3 outside axis of length 3"},
		{"x ← 1‿2‿3\nv ← 0 ↑ x[2 + 9223372036854775807 × ⍳ 5]\n", "integer out of range"},
		{"x ← 1‿2‿3\nv ← ¯2 ↑ x[true‿false‿false]\n", "count exceeds leading length"},
		{"x ← 1‿2‿3\nv ← 0 ↑ x[true‿false]\n", "mask does not match the selected axis"},
		{"x ← 1‿2‿3\nv ← 4 ↑ x[⌽ ⍳ 3]\n", "count exceeds leading length"},
		{"x ← 1‿2‿3\nv ← 0 ↑ x[2…1]\n", "slice bounds out of order"},
		{"x ← 0‿1‿2‿3‿4\ny ← x[¯5 + 2 × ⍳ 6]\n", "index 5 outside axis of length 5"},
		{"x ← 0‿1‿2‿3‿4\ny ← x[¯1 - 2 × ⍳ 4]\n", "index -2 outside axis of length 5"},
		{"x ← 1‿2‿3\ny ← x[9223372036854775808 + ⍳ 4]\n", "integer out of range"},
		{"x ← 1‿2‿3\ny ← x[2 + 9223372036854775807 × ⍳ 4]\n", "integer out of range"},
		{"x ← 1‿2‿3\ny ← x[¯4 - 9223372036854775808 × ⍳ 4]\n", "index -1 outside axis"},
		{"x ← 4‿0 ⍴ ([] ∷ f64[0])\ny ← x[⌽ ⍳ 7]\n", "index 6 outside axis"},
		{"x ← [] ∷ i32[0]\ny ← x[⍳ 2]\n", "index 0 outside axis"},
		{"x ← ⍳ 100\nanswer ← +/ (50 ↑ x) + 51 ↑ x\n", "frames do not agree"},
		{"x ← ⍳ 100\nanswer ← +/ 101 ↑ ⌽ x\n", "count exceeds leading length"},
		{"x ← ⍳ 100\nanswer ← +/ ¯11 ↓ 10 ↑ x\n", "count exceeds leading length"},
		{"x ← ⍳ 100\nanswer ← +/ (97 ↓ x) ÷ 0\n", "division by zero at index 0"},
		{"x ← ⍳ 100\nanswer ← +/ (97 ↓ x) ÷ (97 ↓ x) - 98\n", "division by zero at index 1"},
		{"x ← ⍳ 100\nanswer ← 1 +/ (⌽ x) ÷ 2\n", "expected a scalar seed"},
		{"x ← ⍳ 100\nanswer ← (71 ↓ ⌽ x)[29]\n", "index 29 outside axis of length 29"},
	}
	for _, c := range errors {
		env.fault(t, c.body, c.reason)
	}
	t.Logf("%d identical failures across segmented and ordinary calculations", len(errors))
}
