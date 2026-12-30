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

func TestNumericBuffers(t *testing.T) {
	t.Run("values", testBufferConversions)
	t.Run("precedence", testConversionErrors)
	t.Run("digits", testDigitCounts)
	t.Run("packed", testPackedDigits)
	t.Run("compact", testCompactDigits)
	t.Run("checked", testDigitChecks)
	t.Run("quotients", testQuotients)
	t.Run("float", testFloatingColumns)
}

// The same decoded value must be available from a digit vector in
// any machine width. Separate the mathematical result from its storage.
func testPackedDigits(t *testing.T) {
	rng := rand.New(rand.NewSource(2913))
	var body strings.Builder
	groups := 0
	for _, f := range integerForms() {
		fmt.Fprintf(&body, "\"%s exact expansion\" ⊨\n", f.name)
		groups++
		lo, hi := f.bounds()
		raw := []uint64{lo, hi, 0, 1, hi - 1, lo + 1}
		expected := make([]string, len(raw))
		for k, v := range raw {
			expected[k] = strings.Replace(f.show(v), "-", "¯", 1)
		}
		fmt.Fprintf(&body, `    m ← 2‿3 ⍴ %s
    expected ← 2‿3 ⍴ %s
    (⊥ m) ≡ expected
    (⊥ "row"‿"col" @ m) ≡ "row"‿"col" @ expected
    (⊥ %s) ≡ ℤ
    (⊥ %s[·,2]) ≡ ℤ[·,2]
    (⊥ %s) ≡ %s
    (256 ⊥ %s) ≡ 0
`, f.strand(raw), strings.Join(expected, "‿"), f.name, f.name, f.literal(hi), expected[1], f.strand(nil))
		for _, n := range []int{1, 2, 7, 13, 31, 64, 127} {
			base := new(big.Int).Add(new(big.Int).SetUint64(hi), big.NewInt(1))
			digits := make([]uint64, n)
			bases := make([]big.Int, n)
			var same, mixed big.Int
			for k := range digits {
				x := rng.Uint64() & hi
				if k == 0 {
					x = hi
				}
				digits[k] = x
				d := new(big.Int).SetUint64(x)
				bases[k].Add(base, big.NewInt(int64(k%7)))
				same.Add(same.Mul(&same, base), d)
				mixed.Add(mixed.Mul(&mixed, &bases[k]), d)
			}
			fmt.Fprintf(&body, "    (%s ⊥ %s) ≡ %s\n", base, f.strand(digits), &same)
			fmt.Fprintf(&body, "    (%s ⊥ %s) ≡ %s\n", productStrand(bases, ""), f.strand(digits), &mixed)
		}
	}
	body.WriteString(`"Byte digits accept slices and preserve prior arithmetic" ⊨
    (10 ⊥ b"123456789" - 48u8) ≡ 123456789
    (10 ⊥ 1 ↓ 1u8‿1u8‿0u8) ≡ 10
    (10 ⊥ 9‿5‿1 - 1) ≡ 840
    (10 ⊥ 9i16‿5i16‿1i16 - 1i16) ≡ 840
    (⊥ 2 ↓ 0u8‿1u8‿2u8‿3u8) ≡ 2‿3
    (10 ⊥ u8[16]) ≡ ℤ
    (10 ⊥ ⊥ u8[16]) ≡ ℤ
`)
	env := installed(t)
	app := env.write(t, body.String())
	ir := env.compiler(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_widen", "hp_decode_digits", "hp_borrow_drop")
	for _, mode := range bothModes {
		env.test(t, app, groups+1, mode...)
	}
}

func testBufferConversions(t *testing.T) {
	rng := rand.New(rand.NewSource(731))
	var script strings.Builder
	var expected []string
	for j, radix := range []int{2, 3, 7, 10, 13, 16, 36, 64, 127, 128, 251, 256} {
		name := "Unpack" + string(rune('A'+j))
		bias := min(48, 256-radix)
		adjustment := ""
		if bias != 0 {
			adjustment = fmt.Sprintf(" - %du8", bias)
		}
		fmt.Fprintf(&script, "%s bytes ← %d ⊥ ⊥ bytes%s\n", name, radix, adjustment)
		for _, n := range []int{2, 18, 19, 20, 33, 75, 141} {
			data := make([]byte, n)
			base, value := big.NewInt(int64(radix)), new(big.Int)
			for i := range data {
				digit := rng.Intn(radix)
				if n == 141 {
					digit = radix - 1
				}
				value.Mul(value, base).Add(value, big.NewInt(int64(digit)))
				data[i] = byte(bias + digit)
			}
			fmt.Fprintf(&script, "⎕ std.io.console.Print %s %s\n", name, byteStrand(data))
			expected = append(expected, value.String())
		}
	}
	for _, f := range integerForms() {
		low, high := f.bounds()
		values := []uint64{low, high, 1, 0}
		for i := 0; i < 11; i++ {
			values = append(values, rng.Uint64()&f.mask())
		}
		var words []string
		for _, x := range values {
			words = append(words, f.show(x))
		}
		exact := strings.ReplaceAll(strings.Join(words, "‿"), "-", "¯")
		fmt.Fprintf(&script, "⎕ std.io.console.Print (%s std.math.number.Convert %s).converted\n", f.name, exact)
		fmt.Fprintf(&script, "⎕ std.io.console.Print (%s std.math.number.Convert 1u8‿2u8‿3u8).converted\n", f.name)
		fmt.Fprintf(&script, "⎕ std.io.console.Print (ℤ std.math.number.Convert %s).converted\n", f.strand(values))
		formatted := "[" + strings.Join(words, " ") + "]"
		expected = append(expected, formatted, "[1 2 3]", formatted)
	}
	for _, literal := range []string{"-0", "001", "18446744073709551615", "18446744073709551616", strings.Repeat("9", 38), "-" + strings.Repeat("1234567890", 100)} {
		fmt.Fprintf(&script, "⎕ std.io.console.Print (ℤ std.math.number.Parse %q).number\n", literal)
		n, ok := new(big.Int).SetString(literal, 10)
		if !ok {
			t.Fatal("broken decimal fixture")
		}
		expected = append(expected, n.String())
	}
	app := source(t, script.String())
	ir := run(t, "explain", app, "--ir")
	if strings.Count(ir, "hp_decode_digits") < 13 || strings.Count(ir, "hp_convert_column") < 24 {
		t.Fatal("missing packed radix or conversion lowering")
	}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
	t.Logf("%d packed values checked", len(expected))
}

// Check digit order and length independently, including 63-bit groups
// spanning three limbs and bases larger than a machine word.
func testDigitCounts(t *testing.T) {
	rng := rand.New(rand.NewSource(91027))
	var body strings.Builder
	body.WriteString(`base Count x ← ≢ base ⊤ x
base Digits x ← base ⊤ x
"Scalar and vector radices" ⊨
    (2 Count 0) ≡ 1
    (10 Digits 0) ≡ [0]
    (2 Digits 5) ≡ 1‿0‿1
    (2 ⊤ ℤ) ≡ ℤ[·]
    (ℤ ⊤ 42) ≡ ℤ[·]
    (2 Count ℤ) ≡ ℤ
    (8‿10 Count 14) ≡ 2
    (5‿5 Digits 4) ≡ 0‿4
    (256 Count 2 ⋆ 65535) ≡ 8192
`)
	bases := []int64{3, 5, 7, 10, 37, 1777, 65535, 65537}
	var radices []*big.Int
	for _, b := range bases {
		radices = append(radices, big.NewInt(b))
	}
	for _, bits := range []uint{1, 2, 3, 4, 5, 7, 8, 11, 15, 16, 30, 31, 32, 33, 37, 41, 46, 48, 57, 62, 63, 64, 65, 123} {
		radices = append(radices, new(big.Int).Lsh(big.NewInt(1), bits))
	}
	for i, base := range radices {
		num := new(big.Int).Rand(rng, new(big.Int).Lsh(big.NewInt(1), uint(257+i*5)))
		n := new(big.Int).Set(num)
		var rev []string
		for n.Sign() > 0 {
			d := new(big.Int)
			n.QuoRem(n, base, d)
			rev = append(rev, d.String())
		}
		digits := make([]string, len(rev))
		for j, d := range rev {
			digits[len(digits)-1-j] = d
		}
		fmt.Fprintf(&body, "    (%s Count %s) ≡ %d\n    (%s Digits %s) ≡ %s\n", base, num, len(rev), base, num, strings.Join(digits, "‿"))
	}
	app := source(t, body.String())
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_digit_count")
	for _, flags := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, flags...)...), "1 passed")
	}
}

func testQuotients(t *testing.T) {
	rng := rand.New(rand.NewSource(9163))
	literal := func(n *big.Int) string { return strings.Replace(n.String(), "-", "¯", 1) }
	var body strings.Builder
	body.WriteString(`n Down d ← ⌊ n ÷ d
n Up d ← ⌈ n ÷ d
"Integer quotients" ⊨
    (ℤ Down 3) ≡ ℤ
    (7r2 Up 2) ≡ 2
    (1f64 Down 2f64) ≡ 0f64
    (1‿2‿3 Up 2) ≡ 1‿1‿2
`)
	for i := 0; i < 97; i++ {
		n := new(big.Int).Rand(rng, new(big.Int).Lsh(big.NewInt(1), uint(1+i*14)))
		d := new(big.Int).Rand(rng, new(big.Int).Lsh(big.NewInt(1), uint(1+i*7)))
		d.Add(d, big.NewInt(1))
		if i%2 != 0 {
			n.Neg(n)
		}
		if i%4 > 1 {
			d.Neg(d)
		}
		if i%7 == 0 {
			n.Mul(n, d)
		}
		r := new(big.Int)
		q := new(big.Int)
		q.QuoRem(n, d, r)
		up := new(big.Int).Set(q)
		if r.Sign() != 0 {
			if n.Sign() == d.Sign() {
				up.Add(up, big.NewInt(1))
			} else {
				q.Sub(q, big.NewInt(1))
			}
		}
		fmt.Fprintf(&body, "    (%s Down %s) ≡ %s\n    (%s Up %s) ≡ %s\n", literal(n), literal(d), literal(q), literal(n), literal(d), literal(up))
	}
	app := source(t, body.String())
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_floor_ratio", "hp_ceil_ratio")
	for _, flags := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, flags...)...), "1 passed")
	}
}

func testConversionErrors(t *testing.T) {
	// When the second subtraction fails, it takes precedence over the
	// invalid first digit because the producer runs before the reduction.
	tests := []struct{ code, diagnostic string }{
		{"10 ⊥ ⊥ 90u8‿45u8 - 48u8", "index 1"},
		{"10 ⊥ ⊥ 90u8‿48u8 - 48u8", "digit outside its radix"},
		{"16 ⊥ ⊥ 1‿2", "expected fixed-width integer data"},
		{"10 ⊥ 52u8‿58u8‿1u8 - 48u8", "index 2"},
		{"10 ⊥ 52u8‿58u8‿49u8 - 48u8", "digit outside its radix"},
		{"10 ⊥ 0u8‿10u8", "digit outside its radix"},
		{"2‿3 ⊥ 1i64‿¯1i64", "digit outside its radix"},
		{"2 ⊥ 2‿2 ⍴ 0u16‿1u16‿1u16‿0u16", "invalid radix shapes"},
		{"2‿1 ⊥ 1u32‿3u32", "each radix must be at least two"},
		{"⊥ 1f32", "expected fixed-width integer data"},
		{"≢ 1 ⊤ 12", "each radix must be at least two"},
		{"≢ 10 ⊤ ¯4", "cannot encode a negative number"},
		{"≢ 2 ⊤ 4‿9", "invalid radix shapes"},
		{"≢ 2‿2 ⊤ 8", "value exceeds radix capacity"},
		{"⌊ 1 ÷ 0", "division by zero"},
		{"⌈ 1i32 ÷ 2i32", "division requires exact or floating inputs"},
		{"16 ⊥ ⊥ 2‿2 ⍴ 1u8‿2u8‿3u8‿4u8", "invalid radix shapes"},
		{"(u8 std.math.number.Convert 255‿256).converted", "missing field converted"},
		{"(i64 std.math.number.Convert 1‿18446744073709551615).converted", "missing field converted"},
		{"(f32 std.math.number.Convert 0i32‿16777217i32‿2i32).converted", "missing field converted"},
		{"(f32 std.math.number.Convert 0i64‿¯16777217i64).converted", "missing field converted"},
		{"(f32 std.math.number.Convert 18446744073709551615u64‿2u64).converted", "missing field converted"},
		{"(f64 std.math.number.Convert 0u64‿9007199254740993u64).converted", "missing field converted"},
		{"(f64 std.math.number.Convert 0i64‿¯9007199254740993i64).converted", "missing field converted"},
	}
	var body strings.Builder
	body.WriteString("Try i ←\n")
	for j, rule := range tests {
		fmt.Fprintf(&body, "    i ≡ \"%d\" : %s\n", j, rule.code)
	}
	app := source(t, body.String()+`    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	optimized := filepath.Join(filepath.Dir(app), executableName("compiled"))
	reference := filepath.Join(filepath.Dir(app), executableName("reference"))
	run(t, "build", app, "--grant", "argv", "-o", optimized)
	run(t, "build", app, "--grant", "argv", "--no-opt", "-o", reference)
	for i, rule := range tests {
		actual := execute(t, true, optimized, strconv.Itoa(i))
		want := execute(t, true, reference, strconv.Itoa(i))
		if actual != want || !strings.Contains(actual, rule.diagnostic) {
			t.Errorf("wrong fault for %s\n%s\n%s", rule.code, actual, want)
		}
	}
}

// Cover direct packed conversion for every signed and unsigned width.
// Expected words use exact integers, including negative powers of two
// and odd significands at the precision limit of each binary format.
func testFloatingColumns(t *testing.T) {
	var body strings.Builder
	var expected []string
	for _, field := range integerForms() {
		for _, bits := range []uint{32, 64} {
			precision := uint(24)
			if bits == 64 {
				precision = 53
			}
			data := []uint64{0, 1}
			for j := uint(0); j < field.width; j++ {
				power := uint64(1) << j
				data = append(data, power)
				if j <= precision {
					data = append(data, power-1)
				}
				if field.signed {
					data = append(data, (^power+1)&field.mask())
				}
				if j >= precision {
					data = append(data, power-(uint64(1)<<(j-precision)))
				}
			}
			fmt.Fprintf(&body, "⎕ std.io.console.Print u%d ⊥ ⊤ (f%d std.math.number.Convert 1 ↓ %s).converted\n", bits, bits, field.strand(append([]uint64{23}, data...)))
			out := make([]string, len(data))
			for i, v := range data {
				f := float64(v)
				if field.signed {
					f = float64(field.signedValue(v))
				}
				word := math.Float64bits(f)
				if bits == 32 {
					word = uint64(math.Float32bits(float32(f)))
				}
				out[i] = strconv.FormatUint(word, 10)
			}
			expected = append(expected, "["+strings.Join(out, " ")+"]")
		}
	}
	app := source(t, body.String())
	ir := run(t, "explain", app, "--ir")
	checkPlan(t, ir, exactly(16, "hp_convert_column "))
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
}
