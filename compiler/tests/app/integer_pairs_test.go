package app

import (
	"fmt"
	"strings"
	"testing"
)

// Neither operand has a declared form. Exercise the same entry for
// compact integers, other tags and values that must leave the word path.
func testIntegerPairs(t *testing.T) {
	const helpers = `x Plus y ← x + y
x Minus y ← x - y
x Product y ← x × y
x Minimum y ← x ⌊ y
x Maximum y ← x ⌈ y
x Earlier y ← x < y
x Later y ← x > y
x Same y ← x ≡ y
x Other y ← x ≢ y
x Equal y ← x = y
x Order y ←
    x < y : ¯1
    x = y : 0
    1
x Reversed y ←
    ¬ x ≤ y : 0
    x ≥ y : 1
    x ≠ y : 2
    3
⎕ After item ←
    _ ← ⎕ std.io.console.Print true
    item.a + item.b
`
	var tests strings.Builder
	n := 0
	check := func(want, expression string) {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print (%s) ≡ (%s)\n", want, expression)
		n++
	}
	literal := func(n int64) string {
		return strings.ReplaceAll(fmt.Sprint(n), "-", "¯")
	}
	values := []int64{-(1 << 60), -35001, -1, 0, 1, 41001, 1<<60 - 1}
	for _, a := range values {
		for _, b := range values {
			x, y := literal(a), literal(b)
			order := 0
			if a < b {
				order = -1
			} else if a > b {
				order = 1
			}
			check(literal(int64(order)), x+" Order "+y)
			check(literal(int64(1-order)), x+" Reversed "+y)
			check(literal(a+b), x+" Plus "+y)
			check(literal(a-b), x+" Minus "+y)
		}
	}
	for _, pair := range [][2]string{
		{"¯1435076001", "¯35001 Product 41001"},
		{"1152921504606846976", "¯1152921504606846976 Product ¯1"},
		{"0", "0 Product ¯1152921504606846976"},
		{"¯4", "¯4 Minimum ¯2"}, {"¯2", "¯4 Maximum ¯2"},
		{"true", "¯1 Earlier 0"}, {"false", "¯1 Later 1"},
		{"true", "1 Same 1"}, {"false", "0 Same false"}, {"false", "1 Same 1u8"},
		{"true", "1 Other 1i64"}, {"false", "1 Other 1"}, {"false", "1 Equal 2"},
		{"true", "1u8 Earlier 2u8"}, {"true", "3i64 Later ¯1i64"},
		{"false", "18446744073709551615 Earlier 0"},
		{"true", "⟨a: 7⟩ Same ⟨a: 7⟩"}, {"false", "\"α\" Other \"α\""},
		{"false‿true", "2 Equal 1‿2"}, {"true‿false", "¯1‿1 Earlier 0"},
		{"5‿6", "3 Plus 2‿3"}, {"11‿9", "10 Minus ¯1‿1"},
		{"1152921504606846976i64", "1152921504606846975i64 Plus 1i64"},
		{"¯1152921504606846977i64", "¯1152921504606846976i64 Minus 1i64"},
		{"¯15i64", "¯3i64 Product 5i64"}, {"1152921504606846976i64", "¯1152921504606846976i64 Product ¯1i64"},
		{"255u8", "17u8 Product 15u8"}, {"255u8", "254u8 Plus 1u8"}, {"0u8", "255u8 Minus 255u8"},
		{"255u8", "255u8 Maximum 0u8"}, {"0u8", "0u8 Minimum 255u8"},
		{"true", "18446744073709551615u64 Later 0u64"}, {"true", "255u8 Other 255u32"},
		{"true", "11u64 Same 11u64"}, {"false", "11u64 Same 11u32"},
		{"true", "false Same false"}, {"false", "ℤ Same u8"},
		{"5i64", "2i64 Plus 3i64"}, {"18u8", "6u8 Product 3u8"},
		{"2‿4", "2‿8 Minimum 4"}, {"2‿4", "1‿4 Maximum 2"},
	} {
		check(pair[0], pair[1])
	}
	tests.WriteString(`result ← ⎕ After ⟨a: 1152921504606846975, b: 1⟩
⎕ std.io.console.Print 1152921504606846976 ≡ result
`)
	app := source(t, helpers+tests.String())
	plan := run(t, "explain", app, "--ir")
	want := strings.Fields(strings.Repeat("true ", n+2))
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	for _, name := range []string{"Plus", "Minus", "Product", "Minimum", "Maximum", "Earlier", "Later", "Same", "Other", "Equal", "Order", "Reversed", "After"} {
		requireText(t, plan, name+"  guarded primitive pairs=")
	}
	compareFaults(t, helpers+`Bad n ←
    n ≡ "0" : 255u8 Plus 1u8
    n ≡ "1" : 0u8 Minus 1u8
    n ≡ "2" : 4000000000000000000i64 Product 3i64
    n ≡ "3" : 1 Order 2‿3
    n ≡ "4" : 16u8 Product 16u8
    2‿3 Plus 1‿2‿3
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 6, "program.hap")
}
