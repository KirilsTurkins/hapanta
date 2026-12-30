package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

// Use the arithmetic-geometric mean to derive a full turn independently
// of the fixed-point quarter turn in the source library.
func phaseFloat(x float64) *big.Float { return new(big.Float).SetPrec(1792).SetFloat64(x) }
func fullTurn() *big.Float {
	a := phaseFloat(1)
	b := phaseFloat(0).Sqrt(phaseFloat(0.5))
	t := phaseFloat(0.25)
	p := phaseFloat(1)
	for i := 0; i < 12; i++ {
		mean := phaseFloat(0).Add(a, b)
		mean.Mul(mean, phaseFloat(0.5))
		diff := phaseFloat(0).Sub(a, mean)
		t.Sub(t, diff.Mul(diff.Mul(diff, diff), p))
		b.Sqrt(b.Mul(a, b))
		a = mean
		p.Add(p, p)
	}
	a.Add(a, b)
	return a.Quo(a.Mul(a, a), t.Add(t, t))
}

// Reduce modulo one turn and sum both Taylor series directly on [-π,π].
// There are over 700 precision bits left after the largest reduction.
func referenceTrig(x float64, w uint, turn *big.Float) [3]float64 {
	if math.IsInf(x, 0) || math.IsNaN(x) {
		return [3]float64{math.NaN(), math.NaN(), math.NaN()}
	}
	if math.Abs(x) < 0x1p-60 {
		return [3]float64{x, 1, x}
	}
	z := phaseFloat(math.Abs(x))
	q := phaseFloat(0).Quo(z, turn)
	n, _ := q.Add(q, phaseFloat(0.5)).Int(nil)
	z.Sub(z, q.Mul(q.SetInt(n), turn))
	if math.Signbit(x) {
		z.Neg(z)
	}
	r := precise(0).Set(z)
	p := precise(0).Mul(r, r)
	p.Neg(p)
	sine, cosine := precise(0).Set(r), precise(1)
	ds, dc := precise(0).Set(r), precise(1)
	for k := 2; k <= 160; k += 2 {
		dc.Quo(dc.Mul(dc, p), precise(float64(k*(k-1))))
		ds.Quo(ds.Mul(ds, p), precise(float64(k*(k+1))))
		cosine.Add(cosine, dc)
		sine.Add(sine, ds)
		if dc.MantExp(nil) < -260 && ds.MantExp(nil) < -260 {
			break
		}
	}
	return [3]float64{rounded(sine, w), rounded(cosine, w), rounded(precise(0).Quo(sine, cosine), w)}
}

func trigInputs(w uint) []uint64 {
	raw := func(x float64) uint64 { return floatBits(x, w) }
	sign := uint64(1) << (w - 1)
	inf := raw(math.Inf(1))
	first, bound, limit := uint64(1)<<52, 0x1p-28, 262144.0
	if w == 32 {
		first, bound, limit = 1<<23, 0x1p-13, 256
	}
	var values []uint64
	add := func(x uint64) { values = append(values, x, x|sign) }
	for _, x := range []uint64{0, 1, 2, first - 1, first, first + 1, inf - 1, inf, inf + 1, raw(math.NaN())} {
		add(x)
	}
	for _, x := range []float64{bound, limit, 0.5, 1, math.Pi / 4, math.Pi / 2, math.Pi, 3 * math.Pi / 2, 2 * math.Pi, math.Pi * 128, math.Pi * 65535} {
		for i := -4; i <= 4; i++ {
			add(raw(x) + uint64(i))
		}
	}
	rng := rand.New(rand.NewSource(5142 + int64(w)))
	// Exercise every finite exponent field, with changing signs and
	// fractions. The largest angles need over a thousand bits of π.
	fraction, last := uint(52), uint64(2046)
	if w == 32 {
		fraction, last = 23, 254
	}
	for exponent := uint64(0); exponent <= last; exponent++ {
		bits := exponent<<fraction | rng.Uint64()&(first-1)
		if exponent%2 != 0 {
			bits |= sign
		}
		values = append(values, bits)
	}
	for i := 0; i < 512; i++ {
		// Include arbitrary encodings, nearby multiples of π/2 and
		// values spread throughout the ordinary argument range.
		values = append(values, rng.Uint64()>>(64-w), raw(limit*(2*rng.Float64()-1)))
		k := rng.Intn(int(limit)/2) + 1
		if i%2 == 0 {
			k = -k
		}
		values = append(values, raw(float64(k)*(math.Pi/2))+uint64(i%7)-3)
	}
	return values
}

func TestTrig(t *testing.T) {
	work := t.TempDir()
	turn := fullTurn()
	if rounded(turn, 64) != 2*math.Pi {
		t.Fatalf("reference full turn %.17g", turn)
	}
	var script strings.Builder
	var samples []elementarySample
	script.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	for _, w := range []uint{32, 64} {
		xs := trigInputs(w)
		var data []byte
		var results [][3]float64
		for _, bits := range xs {
			data = appendFloat(data, bits, w)
			results = append(results, referenceTrig(floatValue(bits, w), w, turn))
		}
		save(t, filepath.Join(work, fmt.Sprintf("a%d", w)), string(data))
		fmt.Fprintf(&script, `    x%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "a%[1]d"
`, w, len(xs), w/8)
		for j, name := range []string{"Sin", "Cos", "Tan"} {
			for i, bits := range xs {
				samples = append(samples, elementarySample{name, w, bits, 0, floatBits(results[i][j], w)})
			}
			fmt.Fprintf(&script, `    answer%[2]s%[1]d ← ⎕ std.io.console.Print ⊥ u%[1]d ⊥ ⊤ std.math.%[2]s x%[1]d
`, w, name)
		}
	}
	script.WriteString("    0\n")
	verifyElementary(t, script.String(), samples, work, func(host, ir string) {
		if strings.Contains(host, "AVX2=1") && strings.Contains(host, "FMA=1") {
			requireText(t, ir, "explicit FMA", "ordered guard replay", "hp_guarded_map", "radix length without a digit vector")
		}
	})
}
