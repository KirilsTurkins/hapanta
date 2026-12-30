package app

import (
	"fmt"
	"math"
	"math/rand"
	"strings"
	"testing"
)

func floatValue(bits uint64, width uint) float64 {
	if width == 32 {
		return float64(math.Float32frombits(uint32(bits)))
	}
	return math.Float64frombits(bits)
}

func floatBits(x float64, width uint) uint64 {
	if width == 32 {
		return uint64(math.Float32bits(float32(x)))
	}
	return math.Float64bits(x)
}

// Distinguish the sign of both zeros, exact payload bits and first-match
// precedence. Never approximate a selection as multiplication by 0 or 1.
func testGuards(out *strings.Builder, width uint) {
	word := machineInt{fmt.Sprintf("u%d", width), width, false}
	sign := uint64(1) << (width - 1)
	raw := func(x float64) uint64 { return floatBits(x, width) }
	inf := raw(math.Inf(1))
	nan := raw(math.NaN()) | 0x731
	edges := []uint64{nan, inf, sign | inf, 1, sign | 1, 0, sign, raw(-3), raw(-1), raw(1), raw(2), raw(17), nan | sign, inf - 1}
	random := rand.New(rand.NewSource(int64(width) + 311))
	var left, right, want []uint64
	for i := 0; i < 257; i++ {
		a, b := random.Uint64()&word.mask(), random.Uint64()&word.mask()
		if i < len(edges)*len(edges) {
			a, b = edges[i%len(edges)], edges[i/len(edges)]
		}
		x, y := floatValue(a, width), floatValue(b, width)
		var z uint64
		switch {
		case x != x:
			z = a
		case y != y:
			z = b
		case x == y:
			z = a
		case x > 2 || y <= -1:
			z = b ^ sign
		case !(x >= 0) && x < y:
			z = raw(9)
		case y < 0:
			z = raw(-4)
		default:
			z = b
		}
		left = append(left, a)
		right = append(right, b)
		want = append(want, z)
	}
	fmt.Fprintf(out, `Tail%[1]d x∷f%[1]d ←
    x < 0f%[1]d : ¯4f%[1]d
    x
x∷f%[1]d Decide%[1]d y∷f%[1]d ←
    x ≠ x : x
    y ≠ y : y
    x = y : x
    (x > 2f%[1]d) ∨ y ≤ ¯1f%[1]d : - y
    (¬ x ≥ 0f%[1]d) ∧ x < y : 9f%[1]d
    Tail%[1]d y
"ordered guards %[1]d" ⊨
    a ← f%[1]d ⊥ ⊤ %[2]s
    b ← f%[1]d ⊥ ⊤ %[3]s
    wanted ← %[4]s
    (u%[1]d ⊥ ⊤ a Decide%[1]d b) ≡ wanted
    (u%[1]d ⊥ ⊤ a[0] Decide%[1]d b[0]) ≡ wanted[0]
`, width, word.strand(left), word.strand(right), word.strand(want))
	for n := 1; n <= 33; n++ {
		fmt.Fprintf(out, "    (u%[1]d ⊥ ⊤ (%[2]d ↑ a) Decide%[1]d (%[2]d ↑ b)) ≡ %[2]d ↑ wanted\n", width, n)
	}
}

func TestFloatGuards(t *testing.T) {
	var out strings.Builder
	for _, w := range []uint{32, 64} {
		testGuards(&out, w)
	}
	i := installed(t)
	p := i.write(t, out.String())
	requireText(t, run(t, "explain", p, "--tests", "--ir"), "hp_guarded_map", "mask.≠", "mask.andnot", "mask.≤")
	for _, mode := range cpuModes {
		i.test(t, p, 2, mode...)
	}
	// A guard on a form has no truth value. An empty frame also queries
	// the original scalar. Indexing must stay on the selected path.
	compareFaults(t, `Clip x∷f64 ←
    x < 0f64 : 0f64
    x
Partial x∷f32 ←
    x > 0f32 : x
    (1f32‿2f32)[3]
Try i ←
    i ≡ "0" : Clip f64
    i ≡ "1" : Clip ([] ∷ f64[0])
    Partial 1f32‿1f32‿0f32
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 3, "")
}
