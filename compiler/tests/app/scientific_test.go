package app

import (
	"fmt"
	"math"
	"strconv"
	"strings"
	"testing"
)

// Use a direct Fourier sum and Go's real special functions as independent
// oracles. Inverse round trips alone cannot detect matching sign errors.
func TestScientificComputing(t *testing.T) {
	env := installed(t)
	var src strings.Builder
	src.WriteString("x Near y ← ∧/ , (∣ x - y) < 0.000000001f64\n")
	scalar := func(x float64) string {
		if math.Abs(x) < 1e-14 {
			x = 0
		}
		return strings.ReplaceAll(strconv.FormatFloat(x, 'f', -1, 64), "-", "¯") + "f64"
	}
	vector := func(xs []float64) string {
		if len(xs) == 1 {
			return "[" + scalar(xs[0]) + "]"
		}
		var cells []string
		for _, x := range xs {
			cells = append(cells, scalar(x))
		}
		return strings.Join(cells, "‿")
	}
	count := 0
	start := func(label string) {
		count++
		fmt.Fprintf(&src, "\n%q ⊨\n", label)
	}
	line := func(format string, args ...any) {
		fmt.Fprintf(&src, "    "+format+"\n", args...)
	}
	for _, n := range []int{1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 16, 17, 24, 31, 32, 64, 128} {
		start(fmt.Sprintf("Positive frequency bins at length %d", n))
		x := make([]float64, n)
		for j := range x {
			x[j] = float64((j*j+11*j+2)%13) - 3
		}
		re, im := make([]float64, n/2+1), make([]float64, n/2+1)
		for k := range re {
			for j, v := range x {
				phase := -2 * math.Pi * float64(k*j) / float64(n)
				re[k] += v * math.Cos(phase)
				im[k] += v * math.Sin(phase)
			}
		}
		line("s ← (std.math.fft.Real %s).packed", vector(x))
		line("s.re Near %s", vector(re))
		line("s.im Near %s", vector(im))
		line("(std.math.fft.Restore s).values Near %s", vector(x))
		// Form each lag directly, independently of convolution and FFT code.
		auto := make([]float64, n)
		for lag := range auto {
			for i := lag; i < n; i++ {
				auto[lag] += x[i] * x[i-lag]
			}
		}
		line("(std.math.signal.Autocorrelation %s) Near %s", vector(x), vector(auto))
	}
	// The phase of an imaginary input tests both twiddle components.
	// Use a direct complex sum independently of the real transform.
	for _, n := range []int{4, 8, 24, 32} {
		start(fmt.Sprintf("Complex transform in natural order at length %d", n))
		x, y := make([]float64, n), make([]float64, n)
		for j := range x {
			x[j], y[j] = float64(j%7)-3, float64(j*j%11)-5
		}
		re, im := make([]float64, n), make([]float64, n)
		for k := range re {
			for j, v := range x {
				s, c := math.Sincos(-2 * math.Pi * float64(k*j) / float64(n))
				re[k] += v*c - y[j]*s
				im[k] += v*s + y[j]*c
			}
		}
		line("z ← (std.math.fft.Forward ⟨re: %s, im: %s⟩).spectrum", vector(x), vector(y))
		line("z.re Near %s", vector(re))
		line("z.im Near %s", vector(im))
	}
	start("Real special function reference values")
	for _, x := range []float64{-3.5, -0.5, 0.125, 0.75, 2, 4.25, 8} {
		line("(std.math.special.Gamma %s).gamma Near %s", scalar(x), scalar(math.Gamma(x)))
		line("(std.math.special.Erf %s) Near %s", scalar(x), scalar(math.Erf(x)))
		for _, n := range []int{-1, 0, 3} {
			line("(%s std.math.special.BesselJ %s).bessel Near %s", strings.ReplaceAll(strconv.Itoa(n), "-", "¯"), scalar(x), scalar(math.Jn(n, x)))
		}
	}
	start("Discrete tails compared with direct enumeration")
	for _, n := range []int{1, 5, 23} {
		for _, p := range []float64{0.05, 0.5, 0.95} {
			law := fmt.Sprintf("⟨kind: \"binomial\", n: %d, p: %s⟩", n, scalar(p))
			cdf, choose := 0.0, 1.0
			for k := 0; k <= n; k++ {
				mass := choose * math.Pow(p, float64(k)) * math.Pow(1-p, float64(n-k))
				cdf += mass
				if k == 0 || k == n/2 || k == n {
					line("(%s std.math.distribution.PDF %d).pdf Near %s", law, k, scalar(mass))
					line("(%s std.math.distribution.CDF %d).cdf Near %s", law, k, scalar(cdf))
				}
				choose *= float64(n-k) / float64(k+1)
			}
		}
	}
	start("Symmetric eigenvalues including repeated and negative values")
	for _, p := range [][3]float64{{7, -3, 2}, {1, 0, 1}, {-5, 0.5, -2}, {0, 1, 0}} {
		a, b, c := p[0], p[1], p[2]
		mid, radius := (a+c)/2, math.Hypot((a-c)/2, b)
		line("(std.math.linalg.Eigen [%s‿%s ⋄ %s‿%s]).eigen.values Near %s", scalar(a), scalar(b), scalar(b), scalar(c), vector([]float64{mid - radius, mid + radius}))
	}
	start("Wide deficient system and null directions")
	line("a ← [1f64‿2f64‿3f64 ⋄ 2f64‿4f64‿6f64]")
	line("p ← (std.math.linalg.Pseudoinverse a).inverse")
	line("(a +.× p +.× a) Near a")
	line("(p +.× a +.× p) Near p")
	line("(std.math.linalg.Condition a) ≡ ⟨singular: 1⟩")
	line("(std.math.linalg.Rank 0f64 × a).rank = 0")
	start("Pearson tails from Gaussian and exponential identities")
	for _, k := range []int{0, 1, 5, 10} {
		z := float64(k*k) / 10
		line("(std.math.stats.ChiSquare ⟨observed: %d‿%d, expected: 10‿10⟩).test.probability Near %s", 10+k, 10-k, scalar(math.Erfc(math.Sqrt(z))))
		line("(std.math.stats.ChiSquare ⟨observed: %d‿%d‿10, expected: 10‿10‿10⟩).test.probability Near %s", 10+k, 10-k, scalar(math.Exp(-z)))
		tail3 := math.Erfc(math.Sqrt(z)) + 2*math.Sqrt(z/math.Pi)*math.Exp(-z)
		line("(std.math.stats.ChiSquare ⟨observed: %d‿%d‿10‿10, expected: 10‿10‿10‿10⟩).test.probability Near %s", 10+k, 10-k, scalar(tail3))
		line("(std.math.stats.ChiSquare ⟨observed: %d‿%d‿10‿10‿10, expected: 10‿10‿10‿10‿10⟩).test.probability Near %s", 10+k, 10-k, scalar((1+z)*math.Exp(-z)))
	}
	start("One way tests against the F distribution with two numerator degrees")
	// The three pairs have means 1, 1+k, 1+2k and within-group SSE 6.
	for _, k := range []int{0, 1, 3, 10} {
		tail := math.Pow(1+2*float64(k*k)/3, -1.5)
		line("(std.math.stats.ANOVA ⟨groups: 0‿0‿1‿1‿2‿2, items: 0‿2‿%d‿%d‿%d‿%d⟩).test.probability Near %s", k, 2+k, 2*k, 2+2*k, scalar(tail))
	}
	start("Exact arithmetic and limits at context boundaries")
	for _, n := range []int{3, 12, 31, 100, 256} {
		phi := 0
		for i := 1; i <= n; i++ {
			a, b := n, i
			for b != 0 {
				a, b = b, a%b
			}
			if a == 1 {
				phi++
			}
		}
		line("(std.math.numbertheory.Totient %d).totient = %d", n, phi)
	}
	line("(⟨bits: 53, mode: \"nearestEven\"⟩ std.math.precision.Quantize (1 + 1 ÷ 2 ⋆ 53)).rounded.value = 1")
	line("(\"invalid\" ⍙ ⟨scale: 2, mode: \"bad\"⟩ std.math.decimal.Quantize 0).exists")
	start("Reconstruct a nonsquare rank one tensor from the three mode factors")
	var outer []float64
	for _, a := range []float64{2, -1} {
		for _, b := range []float64{1, 0, 3} {
			for _, c := range []float64{-2, 1} {
				outer = append(outer, a*b*c)
			}
		}
	}
	line("data ← 2‿3‿2 ⍴ %s", vector(outer))
	line("⟨decomposition: d⟩ ↞ std.ml.tensor.HOSVD ⟨input: data, ranks: 1‿1‿1⟩")
	line("Factor i ← , ⊃ d.factors[i]")
	line("restored ← (, d.core)[0] × (Factor 0) ×⌜ (Factor 1) ×⌜ Factor 2")
	line("(⍴ restored) ≡ ⍴ data")
	line("restored Near data")
	line("(\"invalid\" ⍙ std.ml.tensor.HOSVD ⟨input: data, ranks: 3‿1‿1⟩).exists")
	start("Ray intervals agree with one dimensional slab endpoints")
	for _, velocity := range []int{1, 2, 3, 5} {
		line("⟨hit: h%d⟩ ↞ ⟨lower: 0‿0, upper: 4‿2⟩ std.math.geometry.Ray ⟨origin: ¯2‿2, direction: %d‿0⟩", velocity, velocity)
		line("(h%d.enter = 2r%d) ∧ h%d.leave = 6r%d", velocity, velocity, velocity, velocity)
	}
	start("Linear elements reproduce the quadratic nodal solution")
	nodes := []float64{0, .125, .5, .75, 1}
	var expected []float64
	for _, x := range nodes {
		expected = append(expected, x*(1-x))
	}
	line("mesh ← ⟨nodes: %s, ends: 0f64‿0f64, source: 2f64‿2f64‿2f64‿2f64, conductivity: 1f64‿1f64‿1f64‿1f64⟩", vector(nodes))
	line("(std.math.finiteelement.Poisson mesh).values Near %s", vector(expected))
	start("Rejection sampling preserves the state across reservoir chunk boundaries")
	// Reproduce Algorithm R using an independent scalar stream. At capacity
	// five the retained positions depend on both rejected and accepted items.
	stream := int64(456)
	sample := []string{"0", "1", "2", "3", "4"}
	const period = 2147483646
	for i := 5; i < 127; i++ {
		size := int64(i + 1)
		for {
			stream = (stream * 48271) % (period + 1)
			v := stream - 1
			if v < period-period%size {
				if j := v % size; j < int64(len(sample)) {
					sample[j] = strconv.Itoa(i)
				}
				break
			}
		}
	}
	line("seed ← std.math.random.Seed ⟨version: 1, seed: 456⟩")
	line("first ← (seed std.math.random.Reservoir 5).reservoir")
	line("chunk ← (first std.math.random.Feed ⍳ 13).reservoir")
	line("last ← (chunk std.math.random.Feed 13 + ⍳ 114).reservoir")
	line("last.values ≡ %s", strings.Join(sample, "‿"))
	line("last.next.state = %d", stream)

	// Seed 247665088 starts with a rejected draw at width 17.
	// Budgets count every draw, including rejections in a batch.
	for _, tc := range [][3]int{{1, 23, 1}, {23, 16, 15}, {23, 16, 16}, {247665088, 17, 16}, {109, 57, 48}, {981, 128, 128}} {
		state, n, k := int64(tc[0]), tc[1], tc[2]
		start(fmt.Sprintf("Partial shuffle of %d out of %d items", k, n))
		line("state ← std.math.random.Seed ⟨version: 1, seed: %d⟩", state)
		line("sample ← state std.math.random.Sample ⟨items: ⍳ %d, count: %d⟩", n, k)
		order := make([]int, n)
		for i := range order {
			order[i] = i
		}
		const modulus = 2147483647
		draws := 0
		for i := 0; i < k; i++ {
			span := int64(n - i)
			for {
				state = 48271 * state % modulus
				draws++
				if state-1 < (modulus-1)/span*span {
					j := i + int((state-1)%span)
					order[i], order[j] = order[j], order[i]
					break
				}
			}
			line("sample.values[%d] = %d", i, order[i])
		}
		line("sample.next.state = %d", state)
		line("sample.next.remaining = %d", modulus-1-draws)
	}
	start("Coprime counts and divisor sums by exhaustive enumeration")
	for _, n := range []int{1, 2, 3, 4, 8, 10, 16, 30, 45, 64, 81, 127, 144, 255} {
		totient, sum := 0, 0
		for i := 1; i <= n; i++ {
			if n%i == 0 {
				sum += i
			}
			a, b := n, i
			for b != 0 {
				a, b = b, a%b
			}
			if a == 1 {
				totient++
			}
		}
		line("(std.math.numbertheory.Totient %d).totient = %d", n, totient)
		line("(+/ (std.math.numbertheory.Divisors %d).divisors) = %d", n, sum)
	}

	start("Discrete inverse CDF by enumerating fair coin outcomes")
	for _, n := range []int{3, 6, 10} {
		histogram := make([]int, n+1)
		for mask := 0; mask < 1<<n; mask++ {
			heads := 0
			for v := mask; v != 0; v >>= 1 {
				heads += v & 1
			}
			histogram[heads]++
		}
		for _, p := range []float64{0.003, 0.145, 0.613, 0.999} {
			k, sum := 0, histogram[0]
			for float64(sum) < math.Ldexp(p, n) {
				k++
				sum += histogram[k]
			}
			line("(⟨kind: \"binomial\", n: %d, p: 0.5f64⟩ std.math.distribution.Quantile %s).quantile = %df64", n, scalar(p), k)
		}
	}

	start("Polynomial quadrature and interval optimization")
	for _, shift := range []float64{-2.5, 0.125, 3} {
		line("(∣ %s - (std.math.optimize.Minimize ⟨a: ¯4f64, b: 4f64, f: { (⍵ - %s) × ⍵ - %s }, tolerance: 1e¯11f64, limit: 90⟩).minimum) < 1e¯9f64", scalar(shift), scalar(shift), scalar(shift))
		for _, steps := range []int{2, 4, 32} {
			line("(std.math.integrate.Simpson ⟨a: 0f64, b: %s, steps: %d, f: {⍵ × ⍵ × ⍵}⟩).integral Near %s", scalar(shift), steps, scalar(math.Pow(shift, 4)/4))
		}
	}

	start("Boundaries and rejected domains")
	line("(\"invalid\" ⍙ std.math.wavelet.Inverse ⟨levels: ¯1, data: [1f64]⟩).exists")
	line("(\"invalid\" ⍙ std.math.sequence.Series ⟨limit: 5r2⟩).exists")
	line("(\"invalid\" ⍙ ⟨kind: \"binomial\", n: 1r2, p: 0.5f64⟩ std.math.distribution.CDF 1f64).exists")
	line("(\"invalid\" ⍙ std.math.fft.Real []).exists")
	line("(\"domain\" ⍙ 2 std.math.special.BesselJ 13f64).exists")
	line("(\"singular\" ⍙ std.math.linalg.Inverse [1‿0 ⋄ 0‿0]).exists")
	line("(\"invalid\" ⍙ std.math.integrate.Simpson ⟨steps: 3⟩).exists")
	line("(\"invalid\" ⍙ ⟨kind: \"normal\", mean: 0f64, sd: 0f64⟩ std.math.distribution.CDF 0f64).exists")
	path := env.write(t, src.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
	examples := guideListings(t, env.libraryGuide("math/scientific.md"))
	for _, listing := range examples {
		path := env.write(t, listing)
		for _, mode := range bothModes {
			env.test(t, path, 1, mode...)
		}
	}
}
