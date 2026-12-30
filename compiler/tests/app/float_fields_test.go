package app

import (
	"fmt"
	"math"
	"math/rand"
	"strings"
	"testing"
)

func testFloatFields(out *strings.Builder, width uint) {
	w := machineInt{fmt.Sprintf("u%d", width), width, false}
	shift := uint(23)
	if width == 64 {
		shift = 52
	}
	unit := uint64(1) << shift
	sign := uint64(1) << (width - 1)
	raw := func(x float64) uint64 { return floatBits(x, width) }
	inf := raw(math.Inf(1))
	inputs := []uint64{sign, 0, 1, 1 | sign, unit - 1, unit, unit + 1, raw(0.1), raw(-0.2), raw(2.5), raw(-2.5), raw(1), inf, inf | sign, inf - 1, inf + 5, sign | inf | 0x1724}
	rng := rand.New(rand.NewSource(7519))
	for len(inputs) < 197 {
		inputs = append(inputs, rng.Uint64()&w.mask())
	}
	var result, down, up []uint64
	for _, a := range inputs {
		x := floatValue(a, width)
		// Move the exponent to the bottom, and the low bits into its place.
		result = append(result, (a>>shift)|((a&((w.mask()>>shift)>>1))<<shift))
		if math.IsNaN(x) {
			down = append(down, a)
			up = append(up, a)
		} else {
			down = append(down, raw(math.Floor(x)))
			up = append(up, raw(math.Ceil(x)))
		}
	}
	fmt.Fprintf(out, `Fields%[1]d x∷f%[1]d ←
    w ← u%[1]d ⊥ ⊤ x
    e ← (u%[1]d ⍕ ⌊ (⊥ w) ÷ %[2]d).packed
    m ← w ∧∵ %[3]s
    high ← %[2]du%[1]d × m
    f%[1]d ⊥ ⊤ high ∨∵ e
Down%[1]d x∷f%[1]d ←
    x ≠ x : x
    ⌊ x
Up%[1]d x∷f%[1]d ←
    x ≠ x : x
    ⌈ x
"floating fields %[1]d" ⊨
    a ← f%[1]d ⊥ ⊤ %[4]s
    bits ← %[5]s
    lower ← %[6]s
    higher ← %[7]s
    (u%[1]d ⊥ ⊤ Fields%[1]d a) ≡ bits
    (u%[1]d ⊥ ⊤ Down%[1]d a) ≡ lower
    (u%[1]d ⊥ ⊤ Up%[1]d a) ≡ higher
    (u%[1]d ⊥ ⊤ Fields%[1]d a[7]) ≡ bits[7]
    (u%[1]d ⊥ ⊤ Up%[1]d a[8]) ≡ higher[8]
`, width, unit, w.literal((w.mask()>>shift)>>1), w.strand(inputs), w.strand(result), w.strand(down), w.strand(up))
	for n := 1; n <= 19; n++ {
		fmt.Fprintf(out, "    (u%[1]d ⊥ ⊤ Fields%[1]d %[2]d ↑ a) ≡ %[2]d ↑ bits\n", width, n)
	}
}

func TestFloatFields(t *testing.T) {
	var out strings.Builder
	for _, w := range []uint{32, 64} {
		testFloatFields(&out, w)
	}
	i := installed(t)
	p := i.write(t, out.String())
	if strings.Contains(run(t, "host"), "AVX2=1") {
		plan := run(t, "explain", p, "--tests", "--ir")
		requireText(t, plan, "bits.right by 23", "bits.right by 52", "bits.left by 23", "bits.left by 52", "= floor t", "= ceiling t")
	}
	for _, mode := range cpuModes {
		i.test(t, p, 2, mode...)
	}
	// A checked product with unknown high bits must retain its fault.
	compareFaults(t, `Shift x∷f32 ←
    raw ← u32 ⊥ ⊤ x
    f32 ⊥ ⊤ 2u32 × raw
Unsafe i ←
    i ≡ "0" : Shift ¯1f32
    Shift 0f32‿1f32‿¯2f32
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Unsafe env.argv[0]
    0
`, 2, "overflow")
}
