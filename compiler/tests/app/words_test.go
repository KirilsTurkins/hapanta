package app

import (
	"fmt"
	"math"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestWordMaps(t *testing.T) {
	t.Run("integers", testWordIntegers)
	t.Run("faults", testWordFaults)
	t.Run("floating", testWordFloating)
	t.Run("labels", testWordLabels)
	t.Run("masked", testMaskedWords)
	t.Run("maskedFaults", testMaskedFaults)
}

// Every full vector contains extrema for which evaluating a different
// arm would overflow. Only the selected arm contributes a result or fault.
func testMaskedWords(t *testing.T) {
	var code strings.Builder
	for j, f := range integerForms() {
		low, high := f.bounds()
		name := string(rune('A' + j))
		var a, b, expected, delta []uint64
		for n := 0; n < 97; n++ {
			x := []uint64{low, high, 1, 2, high - 1, 4, 0, 9, 11}[n%9]
			y := []uint64{high, 1, 0, low, high, 3, 1, 2, 11}[n%9]
			next := x + 1
			if x == high || (x != low && f.less(y, x)) {
				next = x - 1
			}
			if x == high || x == low {
				delta = append(delta, x)
			} else {
				delta = append(delta, 0)
			}
			a, b, expected = append(a, x), append(b, y), append(expected, next&f.mask())
		}
		fmt.Fprintf(&code, `x∷%[2]s Near%[1]s y∷%[2]s ←
    x = %[3]s : x - 1%[2]s
    x = %[4]s : x + 1%[2]s
    x > y : x - 1%[2]s
    x + 1%[2]s
x∷%[2]s Before%[1]s y∷%[2]s ← x < y
x∷%[2]s Delta%[1]s y∷%[2]s ←
    x = %[3]s : y
    x = %[4]s : y
    x ≥ y : x - y
    x + y
"Active lane guards %[2]s" ⊨
    a ← %[5]s
    b ← %[6]s
    expected ← %[7]s
    (a Near%[1]s b) ≡ expected
    (a Before%[1]s b) ≡ a < b
    (a Before%[1]s 5%[2]s) ≡ a < 5%[2]s
    (5%[2]s Before%[1]s a) ≡ 5%[2]s < a
    (a Delta%[1]s a) ≡ %[8]s
`, name, f.name, f.literal(high), f.literal(low), f.strand(a), f.strand(b), f.strand(expected), f.strand(delta))
		for n := 1; n <= 65; n++ {
			fmt.Fprintf(&code, "    ((%d ↑ a) Near%s %d ↑ b) ≡ %d ↑ expected\n", n, name, n, n)
		}
		code.WriteString("\n")
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "word map", "→ flag")
	if n := strings.Count(ir, "AVX2 lane masks"); n > 0 && n < 24 {
		t.Fatalf("expected 24 packed maps, got %d", n)
	}
	excludeText(t, run(t, "explain", app, "--tests", "--scalar"), "AVX2 lane masks")
	for _, opts := range [][]string{nil, {"--scalar"}, {"--sse2"}, {"--max256"}, {"--no-opt"}} {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "8 passed")
	}
}

func testMaskedFaults(t *testing.T) {
	var decl, guards strings.Builder
	cases := 0
	for j, f := range integerForms() {
		low, high := f.bounds()
		name := string(rune('A' + j))
		fmt.Fprintf(&decl, `x∷%[1]s Try%[2]s y∷%[1]s ←
    x = 1%[1]s : y
    y = 2%[1]s : x - y
    x + y
`, f.name, name)
		fmt.Fprintf(&decl, `x∷%[1]s Bump%[2]s y∷%[1]s ←
    x = 0%[1]s : y + 1%[1]s
    y = 0%[1]s : x + 1%[1]s
    x = 1%[1]s : y - 1%[1]s
    y < x : x - y
    x + y
`, f.name, name)
		boundary := make([]uint64, 129)
		boundary[67], boundary[69] = high, high
		for _, pair := range [][2]string{{f.literal(0), f.strand(boundary)}, {f.strand(boundary), f.literal(0)}} {
			fmt.Fprintf(&guards, "    i ≡ \"%d\" : %s Bump%s %s\n", cases, pair[0], name, pair[1])
			cases++
		}
		for _, fail := range [][2]uint64{{high, 3}, {low, 2}} {
			a, b := make([]uint64, 129), make([]uint64, 129)
			for i := range a {
				a[i], b[i] = 1, high
				if i%2 == 1 {
					a[i], b[i] = 4, 2
				}
			}
			a[67], b[67] = fail[0], fail[1]
			a[68], b[68] = high, 5
			fmt.Fprintf(&guards, "    i ≡ \"%d\" : %s Try%s %s\n", cases, f.strand(a), name, f.strand(b))
			cases++
		}
	}
	compareFaults(t, decl.String()+"Try i ←\n"+guards.String()+`    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, cases, "at index 67")
}

func testWordIntegers(t *testing.T) {
	var code strings.Builder
	rng := rand.New(rand.NewSource(830016))
	for j, f := range integerForms() {
		low, high := f.bounds()
		name := string(rune('A' + j))
		var a, b, want []uint64
		for i := 0; i < 129; i++ {
			x, y := rng.Uint64()&f.mask(), rng.Uint64()&f.mask()
			if i == 0 {
				x, y = low, high
			}
			if i == 1 {
				x, y = high, low
			}
			if i%7 == 3 {
				x = y
			}
			a, b = append(a, x), append(b, y)
			switch {
			case f.less(x, y):
				want = append(want, (x^y)&f.mask())
			case x == y:
				want = append(want, x)
			default:
				want = append(want, (x&^y)&f.mask())
			}
		}
		fmt.Fprintf(&code, `x∷%[2]s Merge%[1]s y∷%[2]s ←
    x < y : x ⊻∵ y
    x = y : x
    x ∧∵ ¬∵ y
"Checked element map %[2]s" ⊨
    a ← %[3]s
    b ← %[4]s
    (a Merge%[1]s b) ≡ %[5]s
    (a Merge%[1]s %[6]s) ≡ a Merge%[1]s [129] std.array.Fill %[6]s
    (%[7]s Merge%[1]s b) ≡ ([129] std.array.Fill %[7]s) Merge%[1]s b
    x ← (3‿43 ⍴ a)@[row,col]
    y ← (3‿43 ⍴ b)@[row,col]
    (, x Merge%[1]s y) ≡ %[5]s

`, name, f.name, f.strand(a), f.strand(b), f.strand(want), f.literal(low), f.literal(high))
	}
	code.WriteString(`Convert x∷u16 ←
    x = 65535u16 : ¯1i32
    (i32 std.math.number.Convert x).converted
Bits x∷i16 ← u16 ⊥ ⊤ x
Int x∷u16 ← i16 ⊥ ⊤ x
AbsBits x∷f32 ← f32 ⊥ ⊤ 2147483647u32 ∧∵ u32 ⊥ ⊤ x
"Output types need not equal input types" ⊨
    (Convert 1u16‿65535u16‿0u16) ≡ 1i32‿¯1i32‿0i32
    (Bits ¯1i16‿¯32768i16‿127i16) ≡ 65535u16‿32768u16‿127u16
    (Int 65535u16‿32768u16‿127u16) ≡ ¯1i16‿¯32768i16‿127i16
    (AbsBits ¯1f32‿2f32‿¯3f32) ≡ 1f32‿2f32‿3f32
`)
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_word_kernel", "independent fixed-width cells", "word map", "bits s")
	for j := range integerForms() {
		requireText(t, ir, fmt.Sprintf("Merge%c  independent fixed-width cells", 'A'+j))
	}
	for _, name := range []string{"Convert", "Bits", "Int"} {
		requireText(t, ir, name+"  independent fixed-width cells")
	}
	// The same-width bit round trip stays in the floating registers.
	requireText(t, ir, "AbsBits → $map_", "hp_guarded_map", "f32 map", "mask.and")
	for _, opts := range [][]string{nil, {"--scalar"}, {"--sse2"}, {"--no-opt"}} {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "9 passed")
	}
}

func testWordFaults(t *testing.T) {
	var decl, guards strings.Builder
	cases := 0
	for j, f := range integerForms() {
		lo, hi := f.bounds()
		name := string(rune('A' + j))
		fmt.Fprintf(&decl, `x∷%[1]s Step%[2]s y∷%[1]s ←
    y = 1%[1]s : x + y
    y = 0%[1]s : x - 1%[1]s
    x × y
`, f.name, name)
		for _, in := range [][2]uint64{{hi, 1}, {lo, 0}, {hi, 2}} {
			fmt.Fprintf(&guards, "    i ≡ \"%d\" : %s Step%s %s\n", cases, f.strand([]uint64{3, 5, in[0], hi}), name, f.strand([]uint64{1, 2, in[1], 1}))
			cases++
		}
	}
	compareFaults(t, decl.String()+"Try i ←\n"+guards.String()+`    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, cases, "at index 2")
}

func testWordLabels(t *testing.T) {
	app := source(t, `Name x∷i16 ←
    x < 0i16 : "−"
    x = 0i16 : ""
    "positive"
Other x∷i16 ←
    x < 0i16 : "low"
    x = 0i16 : "equal"
    "high"
"Different dictionaries" ⊨
    data ← 0i16‿22i16‿¯1i16
    (Name data) ≡ ""‿"positive"‿"−"
    (Other data) ≡ "equal"‿"high"‿"low"
`)
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_word_kernel", "word map", "→ text")
	for _, opts := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "1 passed")
	}
}

// Work from integer encodings to include every class, both signs of
// zero, payloads, and the boundaries either side of the normal range.
type floatLayout struct {
	width            uint
	sign, inf, quiet uint64
}

func (f floatLayout) class(x uint64) string {
	mag := x &^ f.sign
	prefix := ""
	if x&f.sign != 0 {
		prefix = "-"
	}
	switch {
	case mag > f.inf:
		return "nan"
	case mag == f.inf:
		return prefix + "infinity"
	case mag == 0:
		return prefix + "zero"
	case mag < 2*f.quiet:
		return "subnormal"
	default:
		return "normal"
	}
}

func (f floatLayout) next(x, y uint64) uint64 {
	// When both operands are zero the target supplies the sign.
	if x&^f.sign > f.inf {
		return x | f.quiet
	}
	if y&^f.sign > f.inf {
		return y | f.quiet
	}
	if x&^f.sign == 0 && y&^f.sign == 0 {
		return y
	}
	if f.width == 32 {
		return uint64(math.Float32bits(math.Nextafter32(math.Float32frombits(uint32(x)), math.Float32frombits(uint32(y)))))
	}
	return math.Float64bits(math.Nextafter(math.Float64frombits(x), math.Float64frombits(y)))
}

func testWordFloating(t *testing.T) {
	rng := rand.New(rand.NewSource(30921))
	var code strings.Builder
	for _, f := range []floatLayout{{32, 1 << 31, 0x7f800000, 1 << 22}, {64, 1 << 63, 0x7ff0000000000000, 1 << 51}} {
		special := []uint64{}
		for _, sign := range []uint64{0, f.sign} {
			for _, m := range []uint64{0, 1, 2, 2*f.quiet - 1, 2 * f.quiet, 2*f.quiet + 1, f.inf - 1, f.inf, f.inf + 7, f.inf + f.quiet + 9} {
				special = append(special, sign|m)
			}
		}
		var a, b, expected []uint64
		var classes []string
		sample := func(x, y uint64) {
			a = append(a, x)
			b = append(b, y)
			expected = append(expected, f.next(x, y))
			classes = append(classes, strconv.Quote(f.class(x)))
		}
		for _, x := range special {
			for _, y := range special {
				sample(x, y)
			}
		}
		form := machineInt{fmt.Sprintf("u%d", f.width), f.width, false}
		for i := 0; i < 257; i++ {
			sample(rng.Uint64()&form.mask(), rng.Uint64()&form.mask())
		}
		fmt.Fprintf(&code, `"Adjacent floats %[1]d" ⊨
    a ← f%[1]d ⊥ ⊤ %[2]s
    b ← f%[1]d ⊥ ⊤ %[3]s
    (u%[1]d ⊥ ⊤ a std.math.number.Next b) ≡ %[4]s
    (std.math.number.Classify a) ≡ %[5]s
`, f.width, form.strand(a), form.strand(b), form.strand(expected), strings.Join(classes, "‿"))
		for j, c := range []uint64{0, f.sign, f.inf - 1, f.sign | f.inf, f.inf + 1} {
			var left, right []uint64
			for _, x := range a {
				left = append(left, f.next(c, x))
				right = append(right, f.next(x, c))
			}
			fmt.Fprintf(&code, `    c%[1]d ← f%[2]d ⊥ ⊤ %[3]s
    (u%[2]d ⊥ ⊤ a std.math.number.Next c%[1]d) ≡ %[4]s
    (u%[2]d ⊥ ⊤ c%[1]d std.math.number.Next a) ≡ %[5]s
`, j, f.width, form.literal(c), form.strand(right), form.strand(left))
		}
		code.WriteByte('\n')
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "Next  independent fixed-width cells", "Classify  independent fixed-width cells")
	excludeText(t, ir, "hp_std_number_Next", "hp_std_number_Classify")
	if strings.Contains(ir, "AVX2 lane masks") {
		requireText(t, ir, "zero broadcast")
	}
	for _, opts := range [][]string{nil, {"--scalar"}, {"--sse2"}, {"--no-opt"}} {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "2 passed")
	}
}
