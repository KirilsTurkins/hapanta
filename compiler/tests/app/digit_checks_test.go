package app

import (
	"fmt"
	"math/big"
	"strings"
	"testing"
)

// A valid guard is a proof about all bytes in the original vector.
// Exercise both polarities and require the decoder's actual result.
func testDigitChecks(t *testing.T) {
	const helpers = `Outside c∷u8 ← (c < 48u8) ∨ c > 57u8
Decimal bytes ←
    ∨/ Outside bytes : ¯1
    10 ⊥ bytes - 48u8
Packed word ←
    bytes ← ⊤ word
    ∨/ Outside bytes : ¯1
    10 ⊥ bytes - 48u8
Filtered textInput ←
    bytes ← ⊤ textInput
    clean ← bytes[bytes ≠ 95u8]
    ∨/ Outside clean : ¯1
    10 ⊥ clean - 48u8
High bytes ←
    ∨/ (bytes < 200u8) ∨ bytes > 209u8 : ¯1
    10 ⊥ bytes - 200u8
Direct bytes ←
    ∨/ (bytes < 48u8) ∨ bytes > 57u8 : ¯1
    10 ⊥ bytes - 48u8
Within bytes ←
    ∧/ (bytes ≥ 48u8) ∧ bytes ≤ 57u8 : 10 ⊥ bytes - 48u8
    ¯1
Opposite bytes ←
    ¬ ∧/ (bytes ≥ 48u8) ∧ bytes ≤ 57u8 : ¯1
    10 ⊥ bytes - 48u8
Binary bytes ←
    ∨/ bytes > 1u8 : ¯1
    2 ⊥ ⊥ bytes
Flipped bytes ←
    ∧/ 2u8 > bytes : 2 ⊥ ⊥ bytes
    ¯1
Strict bytes ←
    ∨/ (bytes < 48u8) ∨ bytes > 56u8 : ¯1
    10 ⊥ bytes - 48u8
Loose bytes ←
    ∨/ (bytes < 48u8) ∨ bytes > 58u8 : ¯1
    10 ⊥ bytes - 48u8
a Different b ←
    ∨/ Outside a : ¯1
    10 ⊥ b - 48u8
Shared bytes ←
    ok ← ∧/ (bytes ≥ 48u8) ∧ bytes ≤ 57u8
    ok : ⟨ok: ok, value: 10 ⊥ bytes - 48u8⟩
    ⟨ok: ok, value: ¯1⟩
⎕ Saved bytes ←
    ∨/ Outside bytes : ¯1
    _ ← ⎕ std.io.console.Print 77
    10 ⊥ bytes - 48u8
`
	var tests strings.Builder
	var expected []string
	check := func(expr, answer string) {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print %s\n", expr)
		expected = append(expected, answer)
	}
	vector := func(data []byte) string {
		if len(data) == 0 {
			return "b\"\""
		}
		return byteStrand(data)
	}
	decimal := func(data []byte) {
		want := "-1"
		value, ok := new(big.Int).SetString(string(data), 10)
		if ok {
			want = value.String()
		}
		if len(data) == 0 {
			want = "0"
		}
		for _, name := range []string{"Decimal", "Direct", "Within", "Opposite"} {
			check(name+" "+vector(data), want)
		}
	}
	// Beyond the 18-digit proof, each prefix byte must decode to
	// exactly zero. Change every position independently, including
	// the boundary immediately before the final 18 digits.
	for _, n := range []int{19, 23, 31, 32} {
		padded := []byte(strings.Repeat("0", n-18) + "152921504606846975")
		decimal(padded)
		for j := range padded {
			for _, ch := range []byte{'/', ':', '1'} {
				altered := append([]byte(nil), padded...)
				altered[j] = ch
				decimal(altered)
			}
		}
		// An unsigned high byte in the machine comparison must not
		// turn into a signed comparison or a check for ASCII zero.
		for _, j := range []int{-1, 0, n - 19, n - 18, n - 1} {
			b := make([]byte, n)
			for i, c := range padded {
				b[i] = c - '0' + 200
			}
			result := "152921504606846975"
			if j >= 0 {
				b[j] = 199
				result = "-1"
			}
			check("High "+vector(b), result)
		}
	}
	for i := 0; i <= 255; i++ {
		decimal([]byte{'1', byte(i), '4'})
	}
	for _, n := range []int{0, 1, 2, 7, 9, 16, 17, 18, 19, 20, 31, 32, 33, 63, 64, 65} {
		data := []byte(strings.Repeat("0", n))
		if n > 0 {
			data[n-1] = '1'
		}
		decimal(data)
		decimal([]byte(strings.Repeat("9", n)))
		for i := range data {
			if i == 0 || i == n-1 || i == n/2 {
				raw := append([]byte(nil), data...)
				raw[i] = '/'
				decimal(raw)
			}
		}
		bits := make([]byte, n)
		result := new(big.Int)
		for i := range bits {
			bits[i] = byte(i % 2)
			result.Lsh(result, 1).Add(result, big.NewInt(int64(bits[i])))
		}
		for _, name := range []string{"Binary", "Flipped"} {
			check(name+" "+vector(bits), result.String())
			check(name+" "+vector(append(bits, 2)), "-1")
		}
	}
	check("Strict b\"19\"", "-1")
	check("Loose b\"19\"", "19")
	check("b\"21\" Different b\"32\"", "32")
	check("b\":1\" Different b\"32\"", "-1")
	check("(Shared b\"19\") ≡ ⟨ok: true, value: 19⟩", "true")
	check("(Shared b\"a9\") ≡ ⟨ok: false, value: ¯1⟩", "true")
	tests.WriteString("done ← ⎕ Saved b\"725\"\n")
	expected = append(expected, "77")
	check("done", "725")
	for _, pair := range [][2]string{{"17", "17"}, {"", "0"}, {"304002", "304002"}, {"81x", "-1"}, {"1λ", "-1"}, {"000000000000000000000000000000000000000000000009", "9"}, {"１２３", "-1"}, {"999999999999999999", "999999999999999999"}} {
		check(fmt.Sprintf("Packed %q", pair[0]), pair[1])
		check(fmt.Sprintf("Filtered %q", "_"+strings.Join(strings.Split(pair[0], ""), "_")+"_"), pair[1])
	}
	app := source(t, helpers+tests.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Decimal  inline predicate entries=1", "Decimal  validated byte spans=1")
	excludeText(t, plan, "Direct  inline predicate entries=")
	for _, name := range []string{"Packed", "Filtered"} {
		requireText(t, plan, name+"  proved node layouts=", name+"  fused radix checks=1")
		excludeText(t, plan, name+"  validated byte spans=")
	}
	for _, name := range []string{"Decimal", "Direct", "Within", "Opposite", "Binary", "Flipped", "High"} {
		requireText(t, plan, name+"  fused radix checks=1")
	}
	for _, name := range []string{"Loose", "Strict", "Different", "Shared", "Saved"} {
		excludeText(t, plan, name+"  fused radix checks=")
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
	t.Logf("verified %d answers in %d modes", len(expected), len(cpuModes))
	// The same captured verb can be called on a cell, lifted over a
	// vector, stored, passed as an argument or consumed as a predicate.
	// A mismatched live selection must keep its own equation and shape.
	const uses = `Outside c∷u8 ← (c < 48u8) ∨ c > 57u8
Letter c∷u8 ← c ≥ 65u8
Apply pair ←
    Test ← pair.test
    ∨/ Test pair.bytes
Bundle bytes ←
    any ← ∨/ Outside bytes
    one ← Outside bytes[0]
    all ← Outside bytes
    ⟨single: one, bad: any, flags: all, test: Outside⟩
⎕ Saved bytes ←
    r ← Bundle bytes
    _ ← ⎕ std.io.console.Print r.bad
    r
one ← Bundle b"19"
⎕ std.io.console.Print one.flags ≡ false‿false
⎕ std.io.console.Print ¬ one.single
⎕ std.io.console.Print ¬ one.bad
two ← ⎕ Saved b"a8"
⎕ std.io.console.Print two.flags ≡ true‿false
⎕ std.io.console.Print two.single
⎕ std.io.console.Print Apply ⟨test: two.test, bytes: b"/123"⟩
⎕ std.io.console.Print ¬ Apply ⟨test: Letter, bytes: b"/123"⟩
⎕ std.io.console.Print Apply ⟨test: Letter, bytes: b"42A"⟩
⎕ std.io.console.Print ¬ Apply ⟨test: two.test, bytes: b"42"⟩
`
	cells := verifyCellModes(t, uses, 10, cpuModes)
	requireText(t, cells, "Bundle  fused byte predicates=1")
	excludeText(t, cells, "Apply  fused byte predicates=")

	compareFaults(t, helpers+`Bad i ←
    i ≡ "0" : Loose b"1:"
    i ≡ "1" : b"17" Different b"4/"
    i ≡ "2" : Decimal 48u8
    i ≡ "3" : Direct "45"
    Within 48‿49
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
}
