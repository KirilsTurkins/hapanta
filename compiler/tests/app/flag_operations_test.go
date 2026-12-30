package app

import (
	"fmt"
	"strings"
	"testing"
)

// Use the same undeclared equations for compact flags, lifted arrays
// and failed guards. A flag, a one-cell mask and a form are distinct.
func testFlagOperations(t *testing.T) {
	const helpers = `Flip x ← ¬ x
x Both y ← x ∧ y
x Either y ← x ∨ y
Right x ← x ∨ false
Left x ← true ∧ x
x Positive y ← (x > 0) ∧ y
x Allow y ←
    x ∨ y : 1
    0
x Block y ←
    ¬ x ∧ y : 1
    0
count March row ←
    count = 0 : row
    (count - 1) March ⟨step: row.step + 1, bit: ¬ row.bit⟩
x Hold y ←
    b ← x ∧ y
    b : b
    ¬ b
⎕ Saved row ←
    b ← row.left ∨ row.right
    _ ← ⎕ std.io.console.Print (¬ row.left) ≡ row.right
    b ∧ row.right
`
	var tests strings.Builder
	n := 0
	check := func(want any, expression string) {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print (%v) ≡ (%s)\n", want, expression)
		n++
	}
	bit := func(flag bool) int {
		if flag {
			return 1
		}
		return 0
	}
	for _, x := range []bool{false, true} {
		check(!x, fmt.Sprintf("Flip %t", x))
		check(x, fmt.Sprintf("Right %t", x))
		check(x, fmt.Sprintf("Left %t", x))
		for _, y := range []bool{false, true} {
			dyad := func(name string) string { return fmt.Sprintf("%t %s %t", x, name, y) }
			check(x && y, dyad("Both"))
			check(x || y, dyad("Either"))
			check(bit(x || y), dyad("Allow"))
			check(bit(!(x && y)), dyad("Block"))
			check(true, dyad("Hold"))
			check(x && y, fmt.Sprintf("%d Positive %t", bit(x), y))
		}
	}
	// Prove the loop visited every step. A constant sentinel returned
	// by the first guard could hide a reversed comparison condition.
	for _, steps := range []int{0, 1, 2, 7, 16, 63, 160, 161} {
		check(fmt.Sprintf("⟨step: %d, bit: %t⟩", steps, steps%2 != 0),
			fmt.Sprintf("%d March ⟨step: 0, bit: false⟩", steps))
	}
	// A logical branch and a numeric comparison can use the same
	// machine flags, but each comparison retains its own condition.
	for j, op := range []string{"=", "≠", "<", "≤", ">", "≥"} {
		name := []string{"Equal", "Distinct", "Less", "AtMost", "Greater", "AtLeast"}[j]
		fmt.Fprintf(&tests, "x %s y ←\n    x %s y : 1\n    0\n", name, op)
		for _, suffix := range []string{"", "i64", "u8"} {
			for x := 0; x <= 2; x++ {
				answer := []bool{x == 1, x != 1, x < 1, x <= 1, x > 1, x >= 1}[j]
				check(bit(answer), fmt.Sprintf("%d%s %s 1%s", x, suffix, name, suffix))
			}
		}
	}
	for _, pair := range [][2]string{
		{"false‿true", "Flip true‿false"},
		{"[false]", "Flip [true]"},
		{"[true]", "[true] Both [true]"},
		{"false‿false", "true‿false Both false‿true"},
		{"true‿true", "true‿false Either false‿true"},
		{"true‿false", "true Both true‿false"},
		{"true‿true", "true‿false Either true"},
		{"true‿false", "Right true‿false"},
		{"true‿false", "Left true‿false"},
		{"true‿false", "1‿¯1 Positive true"},
		{"(false‿true)@[row]", "Flip (true‿false)@[row]"},
		{"(false‿true)@[row]", "(false‿true)@[row] Both (true‿true)@[row]"},
		{"[false‿true ⋄ false‿true]", "Flip [true‿false ⋄ true‿false]"},
		{"[true‿false ⋄ false‿true]", "[true‿false ⋄ false‿false] Either [false‿false ⋄ false‿true]"},
	} {
		check(pair[0], pair[1])
	}
	tests.WriteString(`result ← ⎕ Saved ⟨left: false, right: true⟩
⎕ std.io.console.Print result
`)
	app := source(t, helpers+tests.String())
	plan := run(t, "explain", app, "--ir")
	for _, name := range []string{"Flip", "Both", "Either", "Right", "Left", "Positive", "Allow", "Block", "Hold", "Saved"} {
		requireText(t, plan, name+"  guarded flag operations=")
	}
	requireText(t, plan, "Allow  direct logical branches=1", "Block  direct logical branches=1")
	excludeText(t, plan, "Hold  direct logical branches=", "Saved  direct logical branches=")
	want := strings.Fields(strings.Repeat("true ", n+2))
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	compareFaults(t, helpers+`Bad n ←
    n ≡ "0" : Flip ⟨⟩
    n ≡ "1" : false Both 12u8
    n ≡ "2" : "flag" Either true
    n ≡ "3" : true‿false Both true‿false‿true
    n ≡ "4" : [true] Allow [false]
    n ≡ "5" : [true] Block [false]
    n ≡ "6" : Right 4
    n ≡ "7" : ℤ Both false
    n ≡ "8" : true‿false Either true‿false‿true
    1‿2 Allow false
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 10, "program.hap")
}
