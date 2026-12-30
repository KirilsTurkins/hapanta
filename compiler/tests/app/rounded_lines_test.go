package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// The oracle uses rational numbers, independently of the compiler's
// bounded binary accumulator. Round exactly once, including at ties.
func referenceLine(x, y []float64, width uint) uint64 {
	total := new(big.Rat)
	onlyNegativeZero := len(x) > 0
	plus, minus, invalid := false, false, false
	for j, a := range x {
		b := 1.0
		if y != nil {
			b = y[j]
		}
		negative := math.Signbit(a) != math.Signbit(b)
		if math.IsNaN(a) || math.IsNaN(b) {
			invalid = true
			continue
		}
		if math.IsInf(a, 0) || math.IsInf(b, 0) {
			if a == 0 || b == 0 {
				invalid = true
			} else if negative {
				minus = true
			} else {
				plus = true
			}
			continue
		}
		if !negative || a != 0 && b != 0 {
			onlyNegativeZero = false
		}
		term := new(big.Rat).SetFloat64(a)
		term.Mul(term, new(big.Rat).SetFloat64(b))
		total.Add(total, term)
	}
	switch {
	case invalid || plus && minus:
		return floatBits(math.NaN(), width)
	case plus:
		return floatBits(math.Inf(1), width)
	case minus:
		return floatBits(math.Inf(-1), width)
	case onlyNegativeZero:
		return uint64(1) << (width - 1)
	}
	if width == 32 {
		n, _ := total.Float32()
		return uint64(math.Float32bits(n))
	}
	n, _ := total.Float64()
	return math.Float64bits(n)
}

type binaryObservation struct {
	width  uint
	method string
	want   uint64
}

func checkBinaryObservations(t *testing.T, program, dir string, expected []binaryObservation) {
	t.Helper()
	i := installed(t)
	src := i.write(t, program)
	for n, mode := range cpuModes {
		flags := append([]string{"--grant", "files=read:" + dir, "--grant", "stdout"}, mode...)
		exe := i.build(t, src, fmt.Sprintf("single%d", n), flags...)
		text, _ := i.invoke(t, exe, "", 0)
		fields := strings.Fields(strings.NewReplacer("[", " ", "]", " ").Replace(text))
		if len(fields) != len(expected) {
			t.Fatalf("saw %d of %d results: %.180s", len(fields), len(expected), text)
		}
		for j, r := range expected {
			got, err := strconv.ParseUint(fields[j], 10, int(r.width))
			if err != nil {
				t.Fatal(err)
			}
			if got != r.want && !(math.IsNaN(floatValue(got, r.width)) && math.IsNaN(floatValue(r.want, r.width))) {
				t.Fatalf("mode %v %s #%d f%d got 0x%x, want 0x%x", mode, r.method, j, r.width, got, r.want)
			}
		}
		t.Logf("%v checked %d rounded values", mode, len(expected))
	}
}

func TestRoundedLines(t *testing.T) {
	work := t.TempDir()
	var script strings.Builder
	var samples []binaryObservation
	script.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	rng := rand.New(rand.NewSource(87415))
	for _, w := range []uint{32, 64} {
		smallest := floatValue(1, w)
		largest := floatValue(floatBits(math.Inf(1), w)-1, w)
		negzero := math.Copysign(0, -1)
		p := 53
		if w == 32 {
			p = 24
		}
		bigTerm := math.Ldexp(1, p)
		half := 1 / bigTerm
		for _, n := range []int{2, 3, 7, 33, 513} {
			rows := 1024
			if n > 7 {
				rows = 128
			}
			if n > 100 {
				rows = 16
			}
			tag := fmt.Sprintf("w%dn%d", w, n)
			var left, right []byte
			var dots []binaryObservation
			for i := 0; i < rows; i++ {
				x, y := make([]float64, n), make([]float64, n)
				for j := range x {
					y[j] = 1
				}
				switch i {
				case 0:
					for j := range x {
						x[j] = negzero
					}
				case 1:
					x[0], x[1] = negzero, 0
				case 2:
					x[0], y[0] = smallest, 0.5
				case 3:
					x[0], y[0] = -smallest, 0.5
				case 4:
					x[0], y[0] = 3*smallest, 0.5
				case 5:
					x[0], x[1] = math.Inf(1), math.Inf(-1)
				case 6:
					x[0], y[0] = math.Inf(1), 0
				case 7:
					x[0], x[1] = 1, half
				case 8:
					x[0], x[1] = 1, 3*half
				case 9:
					x[0], x[1] = bigTerm, 1
					if n >= 3 {
						x[2] = -bigTerm
					}
				case 10:
					x[0], x[1] = largest, -largest
					y[0], y[1] = largest, largest
					if n >= 3 {
						x[2] = smallest
					}
				case 11:
					for j := range x {
						x[j], y[j] = largest, largest
						if j >= n/2 {
							x[j] = -largest
						}
					}
				case 12:
					x[0], x[1] = 1, half
					if n >= 3 {
						x[2], y[2] = smallest, smallest
					}
				case 13:
					x[0], y[0] = math.NaN(), -1
				case 14:
					for j := range x {
						x[j], y[j] = 1, -smallest
					}
				default:
					for j := range x {
						x[j], y[j] = floatValue(rng.Uint64(), w), floatValue(rng.Uint64(), w)
						if i%4 == 0 {
							y[j] = floatValue(floatBits(2*rng.Float64()-1, w), w)
						}
						if i%4 == 1 && j%2 == 1 {
							x[j], y[j] = -x[j-1], y[j-1]
						}
						if i%4 == 2 {
							x[j] = floatValue(floatBits(1+rng.Float64(), w), w)
							y[j] = floatValue(floatBits(2*rng.Float64()-1, w), w)
						}
					}
				}
				samples = append(samples, binaryObservation{w, tag + " sum", referenceLine(x, nil, w)})
				dots = append(dots, binaryObservation{w, tag + " dot", referenceLine(x, y, w)})
				for j := range x {
					left = appendFloat(left, floatBits(x[j], w), w)
					right = appendFloat(right, floatBits(y[j], w), w)
				}
			}
			samples = append(samples, dots...)
			save(t, filepath.Join(work, "x"+tag), string(left))
			save(t, filepath.Join(work, "y"+tag), string(right))
			fmt.Fprintf(&script, `    x%[1]s ← f%[2]d ⊥ %[3]d‿%[4]d‿%[5]d ⍴ ⎕ env.files Contents "x%[1]s"
    y%[1]s ← f%[2]d ⊥ %[3]d‿%[4]d‿%[5]d ⍴ ⎕ env.files Contents "y%[1]s"
    a%[1]s ← ⎕ std.io.console.Print ⊥ u%[2]d ⊥ ⊤ ∑ ⍉ x%[1]s
    b%[1]s ← ⎕ std.io.console.Print ⊥ u%[2]d ⊥ ⊤ x%[1]s ∑⍤1 y%[1]s
`, tag, w, rows, n, w/8)
		}
	}
	script.WriteString("    0\n")
	checkBinaryObservations(t, script.String(), work, samples)
}
