package app

import (
	"math/big"
	"math/rand"
	"slices"
	"strings"
	"testing"
)

// Use the definitions in terms of individual centered observations. Keep
// the reference independent of any translated or scaled product formula.
func sampleReport(x, y, weights []*big.Rat, correction int) string {
	n := len(x)
	count := big.NewRat(int64(n), 1)
	sum := func(values []*big.Rat) *big.Rat {
		total := new(big.Rat)
		for _, v := range values {
			total.Add(total, v)
		}
		return total
	}
	product := func(a, b *big.Rat) *big.Rat { return new(big.Rat).Mul(a, b) }
	difference := func(a, b *big.Rat) *big.Rat { return new(big.Rat).Sub(a, b) }
	quotient := func(a, b *big.Rat) *big.Rat { return new(big.Rat).Quo(a, b) }
	mx, my := quotient(sum(x), count), quotient(sum(y), count)
	xx, xy, weighted := new(big.Rat), new(big.Rat), new(big.Rat)
	for i := range x {
		dx, dy := difference(x[i], mx), difference(y[i], my)
		xx.Add(xx, product(dx, dx))
		xy.Add(xy, product(dx, dy))
		weighted.Add(weighted, product(weights[i], x[i]))
	}
	slope := quotient(xy, xx)
	intercept := difference(my, product(slope, mx))
	residuals := new(big.Rat)
	for i := range x {
		prediction := new(big.Rat).Add(intercept, product(slope, x[i]))
		err := difference(y[i], prediction)
		residuals.Add(residuals, product(err, err))
	}
	sorted := slices.Clone(x)
	slices.SortFunc(sorted, (*big.Rat).Cmp)
	quartile := func(k int) *big.Rat {
		i, r := (n-1)*k/4, int64((n-1)*k%4)
		return new(big.Rat).Add(product(sorted[i], big.NewRat(4-r, 4)), product(sorted[i+1], big.NewRat(r, 4)))
	}
	// Compute frequency variance from deviations from the weighted average,
	// independently of the library's translated product calculation.
	weightedMean := quotient(weighted, sum(weights))
	weightedSquares := new(big.Rat)
	for i, v := range x {
		d := difference(v, weightedMean)
		weightedSquares.Add(weightedSquares, product(weights[i], product(d, d)))
	}
	fields := []*big.Rat{
		mx, quotient(xx, count), quartile(1), quartile(2), quartile(3),
		quotient(weighted, sum(weights)), quotient(xy, big.NewRat(int64(n-correction), 1)),
		slope, intercept, residuals, quotient(weightedSquares, sum(weights)), quotient(xx, big.NewRat(int64(n-correction), 1)),
	}
	values := make([]string, len(fields))
	for i, v := range fields {
		values[i] = exactWord(v)
	}
	return "[" + strings.Join(values, " ") + "]"
}

func testWorkflowStatistics(t *testing.T) {
	const runner = `series ← ⟨x: ℤ[sample:n], y: ℤ[sample:n], weights: ℤ[sample:n], scale: ℤ, correction: ℤ⟩
d Scale items ←
    d = 1 : items
    items ÷ d
Evaluate line ←
    ⟨decoded: data⟩ ↞ series std.formats.json.Decode std.text.Utf8 line
    x ← data.scale Scale data.x
    y ← data.scale Scale data.y
    ⟨summary: report⟩ ↞ std.math.stats.Describe x
    ⟨mean: weighted⟩ ↞ std.math.stats.WeightedMean ⟨items: x, weights: data.weights⟩
    ⟨variance: repeated⟩ ↞ std.math.stats.Variance ⟨items: x, frequencies: data.weights, correction: 0⟩
    ⟨variance: adjusted⟩ ↞ std.math.stats.Variance ⟨items: x, correction: data.correction⟩
    ⟨covariance: cov⟩ ↞ std.math.stats.Covariance ⟨x: x, y: y, correction: data.correction⟩
    ⟨fitted: fit⟩ ↞ std.math.stats.FitLine ⟨x: x, y: y⟩
    stats ← report.mean‿report.variance‿report.lowerQuartile‿report.median‿report.upperQuartile
    std.text.Show stats , weighted‿cov‿fit.slope‿fit.intercept‿fit.squaredError‿repeated‿adjusted
`
	rng := rand.New(rand.NewSource(45811))
	var inputs, expected []string
	for _, n := range []int{2, 3, 7, 8, 21, 64} {
		for _, bits := range []uint{0, 68, 127, 254} {
			base := new(big.Int).Lsh(big.NewInt(1), bits)
			for _, scale := range []int64{1, 5, 11} {
				x, y, w := make([]*big.Int, n), make([]*big.Int, n), make([]int64, n)
				a, b, weights := make([]*big.Rat, n), make([]*big.Rat, n), make([]*big.Rat, n)
				for i := range x {
					d := rng.Int63n(101) - 50
					if i < 2 {
						d = int64(i) // Keep the fit identifiable.
					}
					x[i] = new(big.Int).Add(base, big.NewInt(d))
					y[i] = new(big.Int).Sub(big.NewInt(3*d+rng.Int63n(11)-5), base)
					w[i] = rng.Int63n(8)
					if i == 0 {
						w[i]++
					}
					a[i] = new(big.Rat).SetFrac(x[i], big.NewInt(scale))
					b[i] = new(big.Rat).SetFrac(y[i], big.NewInt(scale))
					weights[i] = big.NewRat(w[i], 1)
				}
				correction := rng.Intn(n)
				inputs = append(inputs, workflowJSON(t, map[string]any{
					"x": x, "y": y, "weights": w, "scale": scale, "correction": correction,
				}))
				expected = append(expected, sampleReport(a, b, weights, correction))
			}
		}
	}
	checkLineApplication(t, runner, inputs, expected)
	t.Logf("%d exact paired samples", len(inputs))
}
