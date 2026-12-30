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

// Use an independent high-precision reference for the norm, including
// subnormals. Round once to the requested IEEE format.
func referenceHypot(x, y float64, width uint) float64 {
	if math.IsInf(x, 0) || math.IsInf(y, 0) {
		return math.Inf(1)
	}
	if math.IsNaN(x) || math.IsNaN(y) {
		return math.NaN()
	}
	square := func(x float64) *big.Float {
		a := new(big.Float).SetPrec(256).SetFloat64(x)
		return a.Mul(a, a)
	}
	r := square(x)
	r.Add(r, square(y))
	r.Sqrt(r)
	if width == 32 {
		v, _ := r.Float32()
		return float64(v)
	}
	v, _ := r.Float64()
	return v
}

type normSample struct {
	width uint
	a, b  uint64
}

func (s normSample) check(t *testing.T, actual string) {
	t.Helper()
	got, err := strconv.ParseUint(actual, 10, int(s.width))
	if err != nil {
		t.Fatal(err)
	}
	x, y := floatValue(s.a, s.width), floatValue(s.b, s.width)
	expected := referenceHypot(x, y, s.width)
	want := floatBits(expected, s.width)
	if got != want && !(math.IsNaN(expected) && math.IsNaN(floatValue(got, s.width))) {
		t.Fatalf("f%d Hypot(%x,%x) got %x want %x", s.width, s.a, s.b, got, want)
	}
}

func TestHypot(t *testing.T) {
	i := installed(t)
	var samples []normSample
	var script strings.Builder
	script.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	for _, w := range []uint{32, 64} {
		sign := uint64(1) << (w - 1)
		raw := func(x float64) uint64 { return floatBits(x, w) }
		inf := raw(math.Inf(1))
		normal := uint64(1) << 52
		low, high := 1e-135, 1e135
		if w == 32 {
			normal = 1 << 23
			low, high = 1e-15, 1e15
		}
		edge := []uint64{0, sign, 1, 2, 3, 7, sign | 5, normal - 1, normal, normal + 1, raw(1), raw(-3), raw(4), inf - 1, inf - 2, inf, sign | inf, raw(math.NaN()), inf | 1}
		for _, threshold := range []float64{low, high} {
			k := raw(threshold)
			edge = append(edge, k-1, k, k+1)
		}
		var left, right []byte
		put := func(p []byte, x uint64) []byte {
			if w == 32 {
				return binary.BigEndian.AppendUint32(p, uint32(x))
			}
			return binary.BigEndian.AppendUint64(p, x)
		}
		start := len(samples)
		pair := func(a, b uint64) {
			if w == 32 {
				a, b = uint64(uint32(a)), uint64(uint32(b))
			}
			samples = append(samples, normSample{w, a, b})
			left = put(left, a)
			right = put(right, b)
		}
		for _, x := range edge {
			for _, y := range edge {
				pair(x, y)
			}
		}
		rng := rand.New(rand.NewSource(9701))
		for j := 0; j < 2500; j++ {
			x, y := rng.Uint64(), rng.Uint64()
			if j%2 == 0 {
				y = (x & ^(normal - 1)) | (y & (normal - 1))
			}
			pair(x, y)
		}
		// Stress the range where rounding the scaled norm before undoing
		// the scale can give the wrong final bit.
		for j := 0; j < 2048; j++ {
			mask := sign | (normal - 1)
			pair(rng.Uint64()&mask, rng.Uint64()&mask)
		}
		save(t, filepath.Join(i.work, fmt.Sprintf("a%d", w)), string(left))
		save(t, filepath.Join(i.work, fmt.Sprintf("b%d", w)), string(right))
		fmt.Fprintf(&script, `    x%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "a%[1]d"
    y%[1]d ← f%[1]d ⊥ %[2]d‿%[3]d ⍴ ⎕ env.files Contents "b%[1]d"
    printed%[1]d ← ⎕ std.io.console.Print ⊥ u%[1]d ⊥ ⊤ x%[1]d std.math.Hypot y%[1]d
`, w, len(samples)-start, w/8)
	}
	script.WriteString("    0\n")
	src := i.write(t, script.String())
	if host := run(t, "host"); strings.Contains(host, "FMA=1") {
		plan := run(t, "explain", src, "--ir", "--grant", "files=read:"+i.work, "--grant", "stdout")
		requireText(t, plan, "explicit FMA", "hp_guarded_map")
	}
	for idx, mode := range cpuModes {
		flags := append([]string{"--grant", "files=read:" + i.work, "--grant", "stdout"}, mode...)
		exe := i.build(t, src, fmt.Sprint("norm", idx), flags...)
		result, _ := i.invoke(t, exe, "", 0)
		words := strings.Fields(strings.NewReplacer("[", " ", "]", " ").Replace(result))
		if len(words) != len(samples) {
			t.Fatalf("expected %d values, saw %d in %.100s", len(samples), len(words), result)
		}
		for j, s := range samples {
			s.check(t, words[j])
		}
		t.Logf("%v %d reference results, including NaN classification", mode, len(words))
	}
}
