package app

import (
	"fmt"
	"math/big"
	"strings"
	"testing"
)

// Exercise every width around the proven prefix limit. The largest
// valid digit can be smaller than radix - 1 when the offset is high.
func testCompactDigits(t *testing.T) {
	var script strings.Builder
	var names, expected []string
	for j, spec := range [][2]int{
		{2, 0}, {3, 0}, {4, 1}, {7, 11}, {8, 32}, {10, 48}, {11, 120}, {16, 0}, {36, 48},
		{64, 127}, {126, 129}, {127, 128}, {128, 128}, {129, 0}, {200, 140},
		{251, 5}, {255, 0}, {256, 0}, {256, 1}, {256, 255},
	} {
		base, bias := spec[0], spec[1]
		name := "Unpack" + string(rune('A'+j))
		names = append(names, name)
		expr := "digits"
		if bias != 0 {
			expr += fmt.Sprintf(" - %du8", bias)
		}
		fmt.Fprintf(&script, "%s digits ← %d ⊥ ⊥ %s\n", name, base, expr)
		top := min(base, 256-bias)
		for n := 0; n <= 34; n++ {
			raw := make([]byte, n)
			result := new(big.Int)
			for i := range raw {
				digit := (i*19 + n*7 + 1) % top
				if n%2 == 0 {
					digit = top - 1
				}
				raw[i] = byte(bias + digit)
				result.Mul(result, big.NewInt(int64(base)))
				result.Add(result, big.NewInt(int64(digit)))
			}
			input := byteStrand(raw)
			if n == 0 {
				input = "b\"\""
			}
			fmt.Fprintf(&script, "⎕ std.io.console.Print %s %s\n", name, input)
			expected = append(expected, result.String())
		}
	}
	script.WriteString(`Decimal data ← 10 ⊥ data - 48u8
bias Adjust data ← 10 ⊥ ⊥ data - bias
⎕ After data ←
    _ ← ⎕ std.io.console.Print 77
    10 ⊥ data - 48u8
⎕ std.io.console.Print Decimal b"000372"
⎕ std.io.console.Print Decimal 2 ↓ b"--00123456789012345678"
⎕ std.io.console.Print Decimal b"1152921504606846975"
⎕ std.io.console.Print Decimal b"1152921504606846976"
⎕ std.io.console.Print Decimal b"9999999999999999999"
⎕ std.io.console.Print 48u8 Adjust b"01234"
out ← ⎕ After b"18446744073709551616"
⎕ std.io.console.Print out
`)
	expected = append(expected, "372", "123456789012345678", "1152921504606846975", "1152921504606846976", "9999999999999999999", "1234", "77", "18446744073709551616")
	app := source(t, script.String())
	plan := run(t, "explain", app, "--ir")
	for _, name := range append(names, "After", "Decimal") {
		requireText(t, plan, name+"  inline radix decoders=1")
	}
	excludeText(t, plan, "Adjust  inline radix decoders=")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
	t.Logf("%d packed digits and boundary cases checked", len(expected))
	compareFaults(t, `Decimal data ← 10 ⊥ data - 48u8
High data ← 127 ⊥ ⊥ data - 128u8
Large data ← 251 ⊥ ⊥ data
Bad n ←
    n ≡ "0" : Decimal b"/000"
    n ≡ "1" : Decimal b"99:"
    n ≡ "2" : Decimal b"9:0/"
    n ≡ "3" : High 128u8‿127u8
    n ≡ "4" : High 128u8‿255u8
    n ≡ "5" : Large 250u8‿251u8
    n ≡ "6" : Decimal "2"
    Decimal b"00000000000000000000000000000000a"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 8, "program.hap")
}
