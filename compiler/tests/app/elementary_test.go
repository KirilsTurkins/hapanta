package app

import (
	"encoding/binary"
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// Use at least 160 guard bits. The reference algorithms do not use
// fixed-width arithmetic or the platform's elementary functions.
func precise(x float64) *big.Float { return new(big.Float).SetPrec(224).SetFloat64(x) }
func rounded(v *big.Float, w uint) float64 {
	if w == 32 {
		y, _ := v.Float32()
		return float64(y)
	}
	y, _ := v.Float64()
	return y
}

// Evaluate expm1(x/4096) directly. Doubling by y*(2+y) gives an
// independent reference without any multiple of ln(2).
func referenceExp(x float64, w uint) float64 {
	if math.IsNaN(x) || math.Abs(x) < 0x1p-60 {
		return x
	}
	if x < -50 {
		return -1
	}
	if x > 711 {
		return math.Inf(1)
	}
	z := precise(x / 4096)
	y, t := precise(0), precise(1)
	for k := 1; k < 128; k++ {
		t.Mul(t, z)
		t.Quo(t, precise(float64(k)))
		y.Add(y, t)
		if t.MantExp(nil) < y.MantExp(nil)-230 {
			break
		}
	}
	for k := 0; k < 12; k++ {
		y.Mul(y, t.Add(precise(2), y))
	}
	return rounded(y, w)
}

// Evaluate ln(m) on [1/2,1] and ln(2) by summing the odd series to
// convergence. The input and exponent here retain the exact 1+x sum
// up to the precision of the reference.
func logMantissa(m *big.Float) *big.Float {
	a, b := precise(0).Sub(m, precise(1)), precise(0).Add(m, precise(1))
	z := a.Quo(a, b)
	step := precise(0).Mul(z, z)
	sum, t := precise(0), precise(0)
	for k := 1; k < 401; k += 2 {
		sum.Add(sum, t.Quo(z, precise(float64(k))))
		z.Mul(z, step)
		if z.Sign() == 0 || z.MantExp(nil) < -230 {
			break
		}
	}
	return sum.Mul(sum, precise(2))
}

var lnTwo = logMantissa(precise(2))

func referenceLog(x float64, w uint) float64 {
	if math.IsNaN(x) || math.IsInf(x, 1) || math.Abs(x) < 0x1p-60 {
		return x
	}
	if x == -1 {
		return math.Inf(-1)
	}
	if x < -1 {
		return math.NaN()
	}
	s := precise(1)
	s.Add(s, precise(x))
	k := s.MantExp(s)
	r := logMantissa(s)
	r.Add(r, precise(0).Mul(precise(float64(k)), lnTwo))
	return rounded(r, w)
}

type elementarySample struct {
	op         string
	width      uint
	x, y, want uint64
}

func (s elementarySample) distance(t *testing.T, word string) (uint64, uint64) {
	t.Helper()
	got, err := strconv.ParseUint(word, 10, int(s.width))
	if err != nil {
		t.Fatal(err)
	}
	a, b := floatValue(s.want, s.width), floatValue(got, s.width)
	if math.IsNaN(a) && math.IsNaN(b) {
		return s.want, 0
	}
	if s.want == got {
		return got, 0
	}
	ulps := max(s.want, got) - min(s.want, got)
	if ulps > 1 || math.IsNaN(a) || math.IsNaN(b) || math.IsInf(a, 0) || math.IsInf(b, 0) || a == 0 || b == 0 {
		t.Fatalf("f%d %s input 0x%x,0x%x got 0x%x (%g), want 0x%x (%g), %d ulps", s.width, s.op, s.x, s.y, got, b, s.want, a, ulps)
	}
	return got, ulps
}

func appendFloat(buf []byte, x uint64, w uint) []byte {
	if w == 32 {
		return binary.BigEndian.AppendUint32(buf, uint32(x))
	}
	return binary.BigEndian.AppendUint64(buf, x)
}

func verifyElementary(t *testing.T, script string, samples []elementarySample, work string, checkIR func(string, string)) {
	t.Helper()
	env := installed(t)
	path := env.write(t, script)
	flags := []string{"--grant", "files=read:" + work, "--grant", "stdout"}
	checkIR(run(t, "host"), run(t, append([]string{"explain", path, "--ir"}, flags...)...))
	var baseline []uint64
	for index, mode := range cpuModes {
		exe := env.build(t, path, fmt.Sprint("math", index), append(flags, mode...)...)
		result, _ := env.invoke(t, exe, "", 0)
		words := strings.Fields(strings.NewReplacer("[", " ", "]", " ").Replace(result))
		if len(words) != len(samples) {
			t.Fatalf("expected %d values, saw %d in %.100s", len(samples), len(words), result)
		}
		off := map[string]int{}
		for j, s := range samples {
			got, d := s.distance(t, words[j])
			if d != 0 {
				off[fmt.Sprintf("%s%d", s.op, s.width)]++
			}
			if index == 0 {
				baseline = append(baseline, got)
			} else if got != baseline[j] {
				t.Fatalf("mode %v disagrees on f%d %s(0x%x,0x%x), host 0x%x current 0x%x", mode, s.width, s.op, s.x, s.y, baseline[j], got)
			}
		}
		t.Logf("%v %d reference results, one-ulp differences by operation %v", mode, len(samples), off)
	}
}

func expLogInputs(w uint) []uint64 {
	sign := uint64(1) << (w - 1)
	inf := floatBits(math.Inf(1), w)
	unit := uint64(1) << 52
	if w == 32 {
		unit = 1 << 23
	}
	xs := []uint64{0, sign, 1, 1 | sign, unit, unit - 1, unit + 1, unit | sign, inf, inf - 1, inf | sign, inf + 5, sign | inf | 0x731, floatBits(math.NaN(), w)}
	for _, v := range []float64{-38, -18, -1, -0.5, -0.25, 0.5, 1, 0x1p-25, 0x1p-54, -0x1p-25, -0x1p-54, math.Sqrt2 - 1, 1/math.Sqrt2 - 1, 89, 710, 128 * math.Ln2, 1024 * math.Ln2} {
		a := floatBits(v, w)
		for k := a - 3; k <= a+3; k++ {
			xs = append(xs, k)
		}
	}
	for k := -56; k <= 1024; k += 7 {
		a := floatBits((float64(k)+0.5)*math.Ln2, w)
		xs = append(xs, a-1, a, a+1)
	}
	rng := rand.New(rand.NewSource(7514))
	for j := 0; j < 512; j++ {
		xs = append(xs, rng.Uint64()&(sign*2-1), floatBits(2*rng.Float64()-1, w),
			floatBits(750*rng.Float64()-40, w), floatBits(-1+math.Ldexp(1+rng.Float64(), -rng.Intn(54)), w))
	}
	return xs
}

func TestExpLog(t *testing.T) {
	work := t.TempDir()
	var script strings.Builder
	var samples []elementarySample
	script.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	for _, w := range []uint{32, 64} {
		xs := expLogInputs(w)
		var data []byte
		for _, x := range xs {
			data = appendFloat(data, x, w)
		}
		save(t, filepath.Join(work, fmt.Sprintf("a%d", w)), string(data))
		fmt.Fprintf(&script, `    x%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "a%[1]d"
`, w, len(xs), w/8)
		for _, op := range []string{"Expm1", "Log1p"} {
			reference := referenceExp
			if op == "Log1p" {
				reference = referenceLog
			}
			for _, x := range xs {
				want := floatBits(reference(floatValue(x, w), w), w)
				samples = append(samples, elementarySample{op, w, x, 0, want})
			}
			fmt.Fprintf(&script, `    out%[2]s%[1]d ← ⎕ std.io.console.Print ⊥ u%[1]d ⊥ ⊤ std.math.%[2]s x%[1]d
`, w, op)
		}
	}
	script.WriteString("    0\n")
	verifyElementary(t, script.String(), samples, work, func(host, ir string) {
		if strings.Contains(host, "AVX2=1") && strings.Contains(host, "FMA=1") {
			requireText(t, ir, "explicit FMA", "bits.left by 23", "bits.left by 52", "bits.right by 23", "bits.right by 52", "hp_guarded_map")
		}
	})
}
