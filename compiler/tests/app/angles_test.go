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

// Use the half-angle identity on the reference side. It avoids both
// the octant threshold and the subtraction used by the source algorithm.
func referenceAtan(t *big.Float) *big.Float {
	root := precise(0).Mul(t, t)
	root.Sqrt(root.Add(root, precise(1)))
	z := precise(0).Quo(t, root.Add(root, precise(1)))
	factor := precise(0).Mul(z, z)
	factor.Neg(factor)
	answer := precise(0).Set(z)
	for k := 3; k <= 191; k += 2 {
		z.Mul(z, factor)
		term := precise(0).Quo(z, precise(float64(k)))
		answer.Add(answer, term)
		if term.Sign() == 0 || term.MantExp(nil) < answer.MantExp(nil)-230 {
			break
		}
	}
	return answer.Mul(answer, precise(2))
}

func referenceAngle(y, x float64, w uint, pi *big.Float) float64 {
	if math.IsNaN(x) || math.IsNaN(y) {
		return math.NaN()
	}
	ax, ay := math.Abs(x), math.Abs(y)
	var value *big.Float
	switch {
	case ay == 0:
		value = precise(0)
	case ax == ay:
		value = precise(0).Quo(pi, precise(4))
	case ax == 0 || math.IsInf(ay, 1):
		value = precise(0).Quo(pi, precise(2))
	case math.IsInf(ax, 1):
		value = precise(0)
	default:
		value = referenceAtan(precise(0).Quo(precise(min(ax, ay)), precise(max(ax, ay))))
		if ax < ay {
			value.Sub(precise(0).Quo(pi, precise(2)), value)
		}
	}
	if math.Signbit(x) {
		value.Sub(pi, value)
	}
	return math.Copysign(rounded(value, w), y)
}

func anglePairs(w uint) [][2]uint64 {
	var pairs [][2]uint64
	raw := func(x float64) uint64 { return floatBits(x, w) }
	sign := uint64(1) << (w - 1)
	smallest := uint64(1) << 52
	if w == 32 {
		smallest = 1 << 23
	}
	infinity := raw(math.Inf(1))
	var edges []uint64
	for _, x := range []uint64{0, 1, 2, smallest - 1, smallest, smallest + 1, raw(1), raw(0.5), raw(math.Sqrt2 - 1), raw(math.Sqrt2 + 1), infinity - 1, infinity, infinity + 1, raw(math.NaN())} {
		edges = append(edges, x, x|sign)
	}
	for _, y := range edges {
		for _, x := range edges {
			pairs = append(pairs, [2]uint64{y, x})
		}
	}
	rng := rand.New(rand.NewSource(830 + int64(w)))
	// Also cross the subnormal boundary on the two operands together.
	for k := uint64(1); k < 128; k++ {
		den := smallest + k - 64
		num := (den * k) >> 7
		pairs = append(pairs, [2]uint64{num, den}, [2]uint64{num | sign, den | sign})
	}
	for i := 0; i < 1024; i++ {
		x, y := rng.Uint64()>>(64-w), rng.Uint64()>>(64-w)
		pairs = append(pairs, [2]uint64{y, x})
		a, b := rng.NormFloat64(), rng.NormFloat64()
		pairs = append(pairs, [2]uint64{raw(a), raw(b)})
		p := raw(math.Abs(a)*(math.Sqrt2-1)) + uint64(i%13) - 6
		if i%2 == 0 {
			p |= sign
		}
		if i%3 == 0 {
			pairs = append(pairs, [2]uint64{raw(a), p})
		} else {
			pairs = append(pairs, [2]uint64{p, raw(a)})
		}
	}
	return pairs
}

func TestAngles(t *testing.T) {
	pi := precise(0).Mul(precise(4), referenceAtan(precise(1)))
	work := t.TempDir()
	var script strings.Builder
	var samples []elementarySample
	script.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	for _, w := range []uint{32, 64} {
		pairs := anglePairs(w)
		var xs, ys []byte
		for _, p := range pairs {
			ys = appendFloat(ys, p[0], w)
			xs = appendFloat(xs, p[1], w)
			want := referenceAngle(floatValue(p[0], w), floatValue(p[1], w), w, pi)
			samples = append(samples, elementarySample{"Atan2", w, p[0], p[1], floatBits(want, w)})
		}
		save(t, filepath.Join(work, fmt.Sprintf("x%d", w)), string(xs))
		save(t, filepath.Join(work, fmt.Sprintf("y%d", w)), string(ys))
		fmt.Fprintf(&script, `    x%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "x%[1]d"
    y%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "y%[1]d"
    write%[1]d ← ⎕ std.io.console.Print ⊥ u%[1]d ⊥ ⊤ y%[1]d std.math.Atan2 x%[1]d
`, w, len(pairs), w/8)
	}
	script.WriteString("    0\n")
	verifyElementary(t, script.String(), samples, work, func(host, ir string) {
		if strings.Contains(host, "FMA=1") {
			requireText(t, ir, "explicit FMA", "hp_guarded_map")
		}
	})
}
