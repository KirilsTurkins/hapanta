package app

import (
	"fmt"
	"math/big"
	"math/rand"
	"sort"
	"strconv"
	"strings"
	"testing"
)

// Store fixed integers as bits to exercise both 64-bit endpoints without
// a signed conversion. Decimal text for negative literals uses high minus.
type machineInt struct {
	name   string
	width  uint
	signed bool
}

func integerForms() []machineInt {
	var forms []machineInt
	for _, bits := range []uint{8, 16, 32, 64} {
		forms = append(forms, machineInt{fmt.Sprintf("u%d", bits), bits, false},
			machineInt{fmt.Sprintf("i%d", bits), bits, true})
	}
	return forms
}

func (f machineInt) mask() uint64 { return ^uint64(0) >> (64 - f.width) }
func (f machineInt) bounds() (uint64, uint64) {
	if !f.signed {
		return 0, f.mask()
	}
	high := f.mask() >> 1
	return high + 1, high
}
func (f machineInt) signedValue(x uint64) int64 {
	return int64(x<<(64-f.width)) >> (64 - f.width)
}
func (f machineInt) show(x uint64) string {
	if f.name == "flag" {
		return strconv.FormatBool(x != 0)
	}
	if f.signed {
		return strconv.FormatInt(f.signedValue(x), 10)
	}
	return strconv.FormatUint(x&f.mask(), 10)
}
func (f machineInt) literal(x uint64) string {
	if f.name == "flag" {
		return f.show(x)
	}
	return strings.Replace(f.show(x), "-", "¯", 1) + f.name
}
func (f machineInt) strand(xs []uint64) string {
	if len(xs) == 0 {
		return "([] ∷ " + f.name + "[0])"
	}
	parts := make([]string, len(xs))
	for j, x := range xs {
		parts[j] = f.literal(x)
	}
	if len(parts) == 1 {
		return "[" + parts[0] + "]"
	}
	return strings.Join(parts, "‿")
}
func (f machineInt) less(a, b uint64) bool {
	if f.signed {
		return f.signedValue(a) < f.signedValue(b)
	}
	return a < b
}

// The neighbours of the machine endpoints must be computed with
// independent arbitrary precision, especially MaxUint64 + 1.
func (f machineInt) offset(x uint64, delta int64) string {
	value, ok := new(big.Int).SetString(f.show(x), 10)
	if !ok {
		panic("invalid machine integer fixture")
	}
	value.Add(value, big.NewInt(delta))
	return strings.Replace(value.String(), "-", "¯", 1)
}

func (f machineInt) packedExamples(rng *rand.Rand) string {
	low, high := f.bounds()
	sample := []uint64{low, high, 1, 0, high, low}
	for len(sample) < 31 {
		sample = append(sample, rng.Uint64()&f.mask())
	}
	var distinct, flipped, left, right, sum, order []uint64
	seen := map[uint64]bool{}
	for j, x := range sample {
		if !seen[x] {
			distinct = append(distinct, x)
			seen[x] = true
		}
		flipped = append(flipped, ^x&f.mask())
		order = append(order, uint64(j))
		// Two values drawn from the low half always add without overflow.
		a, b := rng.Uint64()&(high>>1), rng.Uint64()&(high>>1)
		left = append(left, a)
		right = append(right, b)
		sum = append(sum, a+b)
	}
	sort.SliceStable(order, func(i, j int) bool { return f.less(sample[order[i]], sample[order[j]]) })
	exact := f
	exact.name = ""
	var code strings.Builder
	fmt.Fprintf(&code, `"Packed literals, keys and records %[1]s" ⊨
    values ← %[2]s
    (⊥ values) ≡ %[3]s
    (⌽ ⌽ values) ≡ values
    (⍋ values) ≡ %[4]s
    (∪ values) ≡ %[5]s
    (values ∊ values) ≡ [31] std.array.Fill true
    rows ← [⟨amount: %[6]s⟩ ⋄ ⟨amount: %[7]s⟩]
    rows.amount ≡ %[6]s‿%[7]s
    (%[1]s std.math.number.Convert %[8]s) ≡ ⟨converted: %[7]s⟩
    (%[1]s std.math.number.Convert %[9]s) ≡ ⟨converted: %[6]s⟩
    (%[1]s std.math.number.Convert %[10]s) ≡ ⟨range: ⟨⟩⟩
    (%[1]s std.math.number.Convert %[11]s) ≡ ⟨range: ⟨⟩⟩

`, f.name, f.strand(sample), exact.strand(sample), exact.strand(order), f.strand(distinct),
		f.literal(low), f.literal(high), exact.literal(high), exact.literal(low), f.offset(high, 1), f.offset(low, -1))
	seq := func(xs ...uint64) string { return f.strand(xs) }
	fmt.Fprintf(&code, `"Width and signedness through arithmetic %[1]s" ⊨
    x ← %[2]s
    y ← %[3]s
    a ← %[4]s
    b ← %[5]s
    (¬∵ x) ≡ %[6]s
    (x ⊻∵ x) ≡ [31] std.array.Fill %[7]s
    (a + b) ≡ %[8]s
    ((a + b) - a) ≡ b
    (%[9]s × y) ≡ %[10]s
    (+/ y) ≡ %[11]s
    (+\ y) ≡ %[12]s
    (×/ y) ≡ %[13]s
    (+/ 0 ↑ x) ≡ %[7]s
    (⌊/ x) ≡ %[14]s
    (⌈/ x) ≡ %[15]s
    (x[0‿1] < x[1‿0]) ≡ true‿false
    (0‿3‿0‿2 ▽ y) ≡ %[16]s

`, f.name, f.strand(sample), seq(1, 3, 5, 2), f.strand(left), f.strand(right), f.strand(flipped),
		f.literal(0), f.strand(sum), f.literal(2), seq(2, 6, 10, 4), f.literal(11), seq(1, 4, 9, 11),
		f.literal(30), f.literal(low), f.literal(high), seq(3, 3, 3, 2, 2))
	return code.String()
}

func TestFixed(t *testing.T) {
	rng := rand.New(rand.NewSource(1691))
	var cases, literals, errors strings.Builder
	errors.WriteString("Choose command ←\n")
	n := 0
	add := func(expression string) {
		fmt.Fprintf(&errors, "    command ≡ \"%d\" : %s\n", n, expression)
		n++
	}
	for _, f := range integerForms() {
		cases.WriteString(f.packedExamples(rng))
		fmt.Fprintf(&literals, "⎕ std.io.console.Print %s\n", f.strand([]uint64{0, 1}))
		low, high := f.bounds()
		pair := func(x uint64) string { return f.strand([]uint64{0, x}) }
		square := pair(1 << (f.width / 2))
		add("(" + pair(high) + ") + " + pair(1))
		add("(" + pair(low) + ") - " + pair(1))
		add("(" + square + ") × " + square)
		add("+\\ " + f.strand([]uint64{high, 1, 1}))
	}
	app := source(t, cases.String())
	for _, flags := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, flags...)...), "16 passed")
	}
	requireText(t, run(t, "explain", source(t, literals.String()), "--ir"), "Packed 8 array literals")
	errors.WriteString(`    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Choose env.argv[0]
    0
`)
	checkErrors(t, source(t, errors.String()), n, "index 1")
}
