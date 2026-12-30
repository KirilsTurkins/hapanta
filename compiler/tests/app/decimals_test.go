package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"

	"regexp"
	"strconv"
	"strings"
	"testing"
)

const decimalRunner = `Report ⟨number: value⟩ ← u64 ⊥ ⊤ value
Report ⟨invalid: _⟩ ← "invalid"
Report ⟨range: _⟩ ← "range"
Evaluate line ← Report f64 std.math.number.Parse line
`

var decimalPattern = regexp.MustCompile(`^-?([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][+-]?[0-9]+)?$`)

// Use exact rational conversion even for long, barely off-center inputs.
// It is independent of strconv's fast decimal parser and of Hapanta's
// bounded coefficient and sticky-bit rule.
func decimalResult(t *testing.T, s string) string {
	t.Helper()
	return decimalBits(t, s, 64)
}

func decimalBits(t *testing.T, s string, width int) string {
	t.Helper()
	if !decimalPattern.MatchString(s) {
		return "invalid"
	}
	q, ok := new(big.Rat).SetString(s)
	if !ok {
		// The intentionally gigantic exponents are outside Rat's limit.
		mantissa, _, _ := strings.Cut(strings.ToLower(s), "e")
		if strings.Trim(mantissa, "-.0") != "" {
			return "range"
		}
		q = new(big.Rat)
	}
	if width == 32 {
		f, _ := q.Float32()
		if math.IsInf(float64(f), 0) || f == 0 && q.Sign() != 0 {
			return "range"
		}
		bits := math.Float32bits(f)
		if f == 0 && strings.HasPrefix(s, "-") {
			bits |= 1 << 31
		}
		return strconv.FormatUint(uint64(bits), 10)
	}
	f, _ := q.Float64()
	if math.IsInf(f, 0) || f == 0 && q.Sign() != 0 {
		return "range"
	}
	if f == 0 && strings.HasPrefix(s, "-") {
		f = math.Copysign(f, -1)
	}
	return strconv.FormatUint(math.Float64bits(f), 10)
}

// Adjacent finite values and the conceptual successor of the largest
// finite value. Test both sides of their midpoint at 1300 decimal places.
func midwayDecimals(bits uint64) []string {
	a := new(big.Rat).SetFloat64(math.Float64frombits(bits))
	b := new(big.Rat)
	if bits == math.Float64bits(math.MaxFloat64) {
		b.SetInt(new(big.Int).Lsh(big.NewInt(1), 1024))
	} else {
		b.SetFloat64(math.Float64frombits(bits + 1))
	}
	center := a.Add(a, b)
	center.Quo(center, big.NewRat(2, 1))
	step := new(big.Rat).SetFrac(big.NewInt(1), new(big.Int).Exp(big.NewInt(10), big.NewInt(1300), nil))
	return []string{new(big.Rat).Sub(center, step).FloatString(1300), center.FloatString(1300), new(big.Rat).Add(center, step).FloatString(1300)}
}

func TestDecimalFloat(t *testing.T) {
	cases := []string{"", "-", "+", ".", "+1.2", "-.", "-0", "000", "-.0", "0.", "1.", "-1.", ".2", ".05e1", "1.e-1", "1.23E+06", "1e", "1e+", "1e--1", "1.2.3", "1ee2", "0e0e0", "--0", "1_2", " 2", "2 ", "2\t", "2\x00", "²", "１", "¯1", "NaN", "inf", "-Infinity", "0x1.2p3", "4.94e-324", "2e-324", "2.5e-324", "1e-325", "1.7976931348623157e308", "1.7976931348623159e308", "2.2250738585072014e-308", "1e9999", "-0.0e-9999"}
	long := strings.Repeat("0", 4096)
	huge := strings.Repeat("9", 1024)
	cases = append(cases, "1e"+long+"308", "1e+"+huge, "-1.0E-"+huge, "-.0e"+huge, "0e-"+huge, "0e"+huge+"x", "."+long+"7e4096", "5"+long+"e-4096", "3."+long+"2", "5."+long+"z", "1.0e-0"+long+"2")
	for _, bits := range []uint64{0, 1, 2, 3, 7, 1<<52 - 2, 1<<52 - 1, 1 << 52, 1<<52 + 1, math.Float64bits(0.1), math.Float64bits(1) - 1, math.Float64bits(1), math.Float64bits(1) + 1, math.Float64bits(1e130), math.Float64bits(math.MaxFloat64) - 1, math.Float64bits(math.MaxFloat64)} {
		for _, s := range midwayDecimals(bits) {
			cases = append(cases, s, "-"+s)
		}
	}
	rng := rand.New(rand.NewSource(99025))
	for i := 0; i < 512; i++ {
		bits := rng.Uint64()
		f := math.Float64frombits(bits)
		if !math.IsNaN(f) && !math.IsInf(f, 0) {
			cases = append(cases, strconv.FormatFloat(f, 'g', -1, 64))
		}
		n := 1 + rng.Intn(80)
		digits := make([]byte, n)
		for j := range digits {
			digits[j] = byte('0' + rng.Intn(10))
		}
		point := rng.Intn(n + 1)
		s := fmt.Sprintf("%s.%se%+d", digits[:point], digits[point:], rng.Intn(660)-330-point)
		if i%2 == 0 {
			s = "-" + s
		}
		cases = append(cases, s)
	}
	// Cover every power admitted by the exact-operands conversion,
	// both signs and the first coefficient and exponent beyond each
	// width. Both precisions use the same rational oracle below.
	for exponent := -23; exponent <= 23; exponent++ {
		for _, coefficient := range []string{
			"0", "-1", "9371", "-8388607", "9999999", "10000000",
			"54321987654321", "-999999999999999", "1000000000000000",
		} {
			cases = append(cases, fmt.Sprintf("%se%+d", coefficient, exponent))
		}
	}
	var expected []string
	for _, s := range cases {
		expected = append(expected, decimalResult(t, s))
	}
	ir := checkLineApplication(t, decimalRunner, cases, expected)
	requireText(t, ir, "hp_decode_digits", "hp_digit_count", "hp_floor_ratio")
	excludeText(t, ir, "hp_std_number_Parse")

	t.Logf("%d decimal inputs and exact bit patterns", len(cases))
	t.Run("single", func(t *testing.T) { checkSingleDecimals(t, cases) })
	t.Run("fixed", checkParsedIntegers)
}

func checkSingleDecimals(t *testing.T, cases []string) {
	// At binary32 midpoints the rational oracle must round directly.
	// Even a very small perturbation lost by binary64 changes the answer.
	for _, bits := range []uint32{0, 1, 2, 3, 7, 1<<23 - 2, 1<<23 - 1, 1 << 23, 1<<23 + 1, math.Float32bits(.1), math.Float32bits(1) - 1, math.Float32bits(1), math.Float32bits(1) + 1, math.Float32bits(math.MaxFloat32) - 1, math.Float32bits(math.MaxFloat32)} {
		a := new(big.Rat).SetFloat64(float64(math.Float32frombits(bits)))
		b := new(big.Rat)
		if bits == math.Float32bits(math.MaxFloat32) {
			b.SetInt(new(big.Int).Lsh(big.NewInt(1), 128))
		} else {
			b.SetFloat64(float64(math.Float32frombits(bits + 1)))
		}
		center := a.Add(a, b)
		center.Quo(center, big.NewRat(2, 1))
		step := new(big.Rat).SetFrac(big.NewInt(1), new(big.Int).Exp(big.NewInt(10), big.NewInt(250), nil))
		for _, value := range []*big.Rat{new(big.Rat).Sub(center, step), center, new(big.Rat).Add(center, step)} {
			s := value.FloatString(250)
			cases = append(cases, s, "-"+s)
		}
	}
	rng := rand.New(rand.NewSource(68045))
	for i := 0; i < 512; i++ {
		f := math.Float32frombits(rng.Uint32())
		if !math.IsNaN(float64(f)) && !math.IsInf(float64(f), 0) {
			cases = append(cases, strconv.FormatFloat(float64(f), 'g', -1, 32))
		}
	}
	var expected []string
	for _, s := range cases {
		expected = append(expected, decimalBits(t, s, 32))
	}
	ir := checkLineApplication(t, `Report ⟨number: value⟩ ← u32 ⊥ ⊤ value
Report ⟨invalid: _⟩ ← "invalid"
Report ⟨range: _⟩ ← "range"
Evaluate line ← Report f32 std.math.number.Parse std.text.Utf8 line
`, cases, expected)
	requireText(t, ir, "hp_decode_digits", "hp_digit_count", "hp_floor_ratio")
	t.Logf("%d directly rounded binary32 inputs", len(cases))
}

func checkParsedIntegers(t *testing.T) {
	forms := integerForms()
	var body strings.Builder
	rng := rand.New(rand.NewSource(66128))
	for _, f := range forms {
		fmt.Fprintf(&body, "\"Parse %s boundaries\" ⊨\n", f.name)
		lo, hi := f.bounds()
		for _, bits := range []uint64{lo, lo + 1, hi - 1, hi, 0, 1, rng.Uint64() & f.mask()} {
			fmt.Fprintf(&body, "    (%s std.math.number.Parse %q) ≡ ⟨number: %s⟩\n", f.name, f.show(bits), f.literal(bits))
			fmt.Fprintf(&body, "    (%s std.math.number.Parse b%q) ≡ ⟨number: %s⟩\n", f.name, f.show(bits), f.literal(bits))
		}
		low, _ := new(big.Int).SetString(f.show(lo), 10)
		high, _ := new(big.Int).SetString(f.show(hi), 10)
		for _, n := range []*big.Int{low.Sub(low, big.NewInt(1)), high.Add(high, big.NewInt(1))} {
			fmt.Fprintf(&body, "    (%s std.math.number.Parse b%q) ≡ ⟨range: ⟨⟩⟩\n", f.name, n.String())
		}
		for _, invalid := range []string{"", " 8", "+9", "¯8", "33.0", "012e4"} {
			fmt.Fprintf(&body, "    (%s std.math.number.Parse %q) ≡ ⟨invalid: ⟨⟩⟩\n", f.name, invalid)
		}
	}
	env := installed(t)
	path := env.write(t, body.String())
	for _, mode := range bothModes {
		env.test(t, path, len(forms), mode...)
	}
}
