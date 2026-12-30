package app

import (
	"fmt"
	"math"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

// Use rows with known powers of two, then change one cell outside the
// sample. The true answer is rounded once by the rational oracle.
func TestScaledLines(t *testing.T) {
	work := t.TempDir()
	var program strings.Builder
	var samples []binaryObservation
	program.WriteString(loadOctetFiles + "⎕ Main env ⇐\n")
	rng := rand.New(rand.NewSource(925038))
	for _, w := range []uint{32, 64} {
		narrow := func(value float64) float64 { return floatValue(floatBits(value, w), w) }
		largest := floatValue(floatBits(math.Inf(1), w)-1, w)
		tiny := floatValue(1, w)
		for _, n := range []int{63, 64, 65, 66, 67, 81, 127, 128, 129, 514, 4099} {
			tag := fmt.Sprintf("w%dn%d", w, n)
			var left, right []byte
			var dots []binaryObservation
			const rows = 25
			y := make([]float64, n)
			for j := range y {
				y[j] = float64(rng.Intn(2047)-1023) / 1024
				if j == 0 {
					y[j] = 5.0 / 1024
				}
				if n == 81 && j == 49 {
					y[j] = narrow(1.0 / 3)
				}
				if n == 514 && j == 32 {
					y[j] = math.Inf(-1)
				}
				right = appendFloat(right, floatBits(y[j], w), w)
			}
			for i := range rows {
				x := make([]float64, n)
				for j := range x {
					x[j] = float64(rng.Intn(4095)-2047) / 64
					if j == 0 {
						x[j] = -3.0 / 64
					}
					if i > 14 {
						x[j] = narrow(math.Ldexp(x[j], -(i-14)*9))
					}
				}
				mid := (n / 2) &^ 3
				switch i {
				case 0:
					samples = append(samples, binaryObservation{w, tag + " sum", referenceLine(x, nil, w)})
				case 1:
					x[mid] = narrow(0.001)
				case 2:
					x[mid] = math.Inf(1)
				case 3:
					x[mid+1] = math.NaN()
				case 4:
					x[mid+2] = largest
				case 5:
					x[mid+3] = tiny
				case 6:
					x[n-1] = narrow(0.2)
				case 7:
					x[mid], x[mid+1] = largest, -largest
				case 8:
					x[mid], x[mid+1] = math.Inf(-1), math.Inf(1)
				case 9:
					for j := range x {
						x[j] = math.Copysign(0, -1)
					}
				case 10:
					for j := range x {
						x[j] = 0
					}
					x[mid] = 0.5
				case 11:
					x[mid], x[mid+1] = math.Ldexp(1, 48), -math.Ldexp(1, 48)
				case 12:
					for j := range x {
						x[j] = tiny
					}
				case 13:
					for j := range x {
						x[j] = narrow(math.Ldexp(3, -1000))
					}
				case 14:
					for j := range x {
						x[j] = narrow(math.Ldexp(-5, -130))
					}
				}
				for _, value := range x {
					left = appendFloat(left, floatBits(value, w), w)
				}
				dots = append(dots, binaryObservation{w, tag + " row dot", referenceLine(x, y, w)})
			}
			samples = append(samples, binaryObservation{w, tag + " other sum", referenceLine(y, nil, w)})
			samples = append(samples, dots...)
			save(t, filepath.Join(work, "x"+tag), string(left))
			save(t, filepath.Join(work, "y"+tag), string(right))
			fmt.Fprintf(&program, `    x%[1]s ← f%[2]d ⊥ %[3]d‿%[4]d‿%[5]d ⍴ ⎕ env.files Contents "x%[1]s"
    y%[1]s ← f%[2]d ⊥ %[4]d‿%[5]d ⍴ ⎕ env.files Contents "y%[1]s"
    a%[1]s ← ⎕ std.io.console.Print ⊥ u%[2]d ⊥ ⊤ ∑ x%[1]s[0]
    b%[1]s ← ⎕ std.io.console.Print ⊥ u%[2]d ⊥ ⊤ ∑ y%[1]s
    c%[1]s ← ⎕ std.io.console.Print ⊥ u%[2]d ⊥ ⊤ x%[1]s ∑ y%[1]s
`, tag, w, rows, n, w/8)
		}
	}
	program.WriteString("    0\n")
	i := installed(t)
	src := i.write(t, program.String())
	flags := []string{"explain", src, "--ir", "--grant", "files=read:" + work, "--grant", "stdout"}
	if strings.Contains(i.compiler(t, "host"), "AVX2=1") {
		plan := i.compiler(t, append(flags, "--max256")...)
		if strings.Count(plan, "AVX2 scaled exact line sum") != 1 || strings.Count(plan, "AVX2 scaled exact dot product") != 1 {
			t.Fatal("expected one certificate body per valence")
		}
	}
	excludeText(t, i.compiler(t, append(flags, "--sse2")...), "AVX2 scaled exact")
	checkBinaryObservations(t, program.String(), work, samples)
}
