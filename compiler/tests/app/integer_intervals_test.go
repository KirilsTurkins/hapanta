package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Use the same method for direct arguments, fields, nested calls,
// unsigned widths and values that cannot fit a compact machine word.
func testIntegerIntervals(t *testing.T) {
	var program strings.Builder
	program.WriteString(`Inside x ← (x ≥ 1) ∧ x ≤ 5
Rejected x ← (x < 1) ∨ x > 5
Strict x ← (¯8 < x) ∧ 8 > x
Flipped x ← (¯7 > x) ∨ 7 < x
LowerOpen x ← (12 ≥ x) ∧ ¯3 < x
Point x ← (x > ¯1) ∧ x < 1
MaxSpan x ← (x ≥ ¯1152921504606846976) ∧ 1152921504606846975 ≥ x
Wide x ← (x ≥ ¯400000000) ∧ x < 900000000
Negative x ← (x ≥ ¯440000000) ∧ x < ¯439999990
Fixed x ← (x ≥ ¯4i64) ∧ 5i64 ≥ x
Small x ← (x < 92u32) ∨ x ≥ 4294967295u32
Large x ← (x ≥ 1u64) ∧ x < 1152921504606846975u64
Choose x ←
    (1 ≤ x) ∧ x ≤ 5 : 3
    7
Unless x ←
    ¬ (x < 1) ∨ x > 5 : 3
    7
Joined x ← (x ≥ 1) ∧ x ≤ 999999
one Left _ ← (1 ≤ one) ∧ 5 ≥ one
Two x ← (Inside x) ∧ Strict x
Read item ← (1 ≤ item.value) ∧ 5 ≥ item.value
Mixed x ← (x ≥ 5) ∧ x > 1
Empty x ← (x > 5) ∧ x < 6
x Other y ← (x ≥ 1) ∧ y ≤ 5
Long a ← (0 = ≢ a) ∨ (≢ a) > 4
Short a ← (4 ≥ ≢ a) ∧ (≢ a) ≠ 0
Screen a ←
    n ← ≢ a
    (n = 0) ∨ n > 4 : 7
    3
Bounded a ←
    n ← ≢ a
    (n ≥ 1) ∧ n ≤ 4
WideTest x ← (x = 0) ∨ x > 4
a Distinct b ← (0 = ≢ a) ∨ (≢ b) > 4
Different a ← (0 = ≢ a) ∨ (≢ ⍴ a) > 4
Strange a ← (1 = ≢ a) ∨ (≢ a) > 4
Names a ←
    n ← ≢ ⍙ a
    (n ≠ 0) ∧ n < 3
Shared x ←
    first ← x ≥ 1
    ⟨low: first, inside: first ∧ x ≤ 5⟩
⎕ Saved x ←
    good ← (1 ≤ x) ∧ x ≤ 5
    _ ← ⎕ std.io.console.Print good
    ⟨value: x, valid: good⟩
saved ← ⎕ Saved 3
`)
	expected := []string{"true"}
	check := func(lhs, rhs string) {
		fmt.Fprintf(&program, "⎕ std.io.console.Print (%s) ≡ (%s)\n", lhs, rhs)
		expected = append(expected, "true")
	}
	word := func(n int64) string { return strings.ReplaceAll(strconv.FormatInt(n, 10), "-", "¯") }
	check("saved", "⟨value: 3, valid: true⟩")
	for _, v := range []int64{-(1 << 60) - 1, -(1 << 60), -440000001, -440000000, -439999991, -439999990, -400000001, -400000000, -9, -8, -7, -4, -3, -2, -1, 0, 1, 2, 4, 5, 6, 7, 8, 12, 13, 999999, 1000000, 899999999, 900000000, 1<<60 - 1, 1 << 60} {
		x := word(v)
		inside := 1 <= v && v <= 5
		route := "7"
		if inside {
			route = "3"
		}
		for _, q := range []struct {
			name  string
			value bool
		}{
			{"Inside", inside}, {"Rejected", !inside}, {"Strict", v >= -7 && v <= 7},
			{"Flipped", v < -7 || v > 7}, {"LowerOpen", v > -3 && v <= 12}, {"Point", v == 0},
			{"MaxSpan", v >= -(1<<60) && v < (1<<60)}, {"Wide", v >= -400000000 && v < 900000000},
			{"Negative", v >= -440000000 && v < -439999990}, {"Joined", v >= 1 && v <= 999999}, {"Two", inside},
			{"Mixed", v >= 5}, {"Empty", false},
		} {
			check(q.name+" "+x, strconv.FormatBool(q.value))
		}
		check("Choose "+x, route)
		check("Unless "+x, route)
		check(x+" Left 0", strconv.FormatBool(inside))
		check("Read ⟨value: "+x+"⟩", strconv.FormatBool(inside))
		check("Fixed "+x+"i64", strconv.FormatBool(v >= -4 && v <= 5))
	}
	for _, v := range []int64{0, 1, 91, 92, 93, 4294967294, 4294967295} {
		check("Small "+word(v)+"u32", strconv.FormatBool(v < 92 || v >= 4294967295))
	}
	for _, v := range []int64{0, 1, 2, 4294967295, 1<<60 - 2, 1<<60 - 1, 1 << 60, 1 << 61} {
		check("Large "+word(v)+"u64", strconv.FormatBool(v > 0 && v < 1<<60-1))
	}
	check("Inside 0‿1‿3‿5‿6", "false‿true‿true‿true‿false")
	check("Rejected 0‿1‿3‿5‿6", "true‿false‿false‿false‿true")
	check("Inside (0‿2‿6)@[row]", "(false‿true‿false)@[row]")
	check("Inside 0 ↑ [1]", "0 ↑ [true]")
	for _, n := range []int{0, 1, 2, 3, 4, 5, 6, 9, 65, 1234} {
		for _, value := range []string{"⍳ " + strconv.Itoa(n), "(b\"" + strings.Repeat("x", n) + "\")@[item]"} {
			valid := n > 0 && n <= 4
			check("Long "+value, strconv.FormatBool(!valid))
			check("Short "+value, strconv.FormatBool(valid))
			check("Bounded "+value, strconv.FormatBool(valid))
			expected := "7"
			if valid {
				expected = "3"
			}
			check("Screen "+value, expected)
		}
	}
	check("WideTest ¯1", "false")
	check("WideTest 0", "true")
	check("(0 ↑ [1]) Distinct 1‿2", "true")
	check("1‿2 Distinct ⍳ 6", "true")
	check("Different ⍳ 8", "false")
	check("Strange 0 ↑ [1]", "false")
	check("Names ⟨⟩", "false")
	check("Names ⟨one:1,two:2⟩", "true")
	check("Names ⟨one:1,two:2,three:3⟩", "false")
	check("Shared 6", "⟨low: true, inside: false⟩")
	check("2 Other 3", "true")

	app := source(t, program.String())
	plan := run(t, "explain", app, "--ir")
	for _, name := range []string{"Inside", "Rejected", "Strict", "Flipped", "LowerOpen", "Point", "MaxSpan", "Wide", "Negative", "Fixed", "Small", "Large", "Choose", "Unless", "Joined", "Left", "Saved"} {
		requireText(t, plan, name+"  integer interval tests=1")
	}
	for _, name := range []string{"Shared", "Mixed", "Other", "Empty", "Different", "WideTest", "Strange", "Distinct"} {
		excludeText(t, plan, name+"  integer interval tests=")
	}
	for _, name := range []string{"Long", "Short", "Screen", "Bounded", "Names"} {
		requireText(t, plan, name+"  integer interval tests=1", name+"  proven interval inputs=1")
	}
	excludeText(t, plan, "Inside  proven interval inputs=", "Fixed  proven interval inputs=")
	requireText(t, plan, "Choose  direct comparison branches=1", "Unless  direct comparison branches=1")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
	compareFaults(t, `Inside x ← (x ≥ 1) ∧ x ≤ 5
Checked x ←
    (x < 1) ∨ x > 5 : 7
    3
Bad s ←
    s ≡ "0" : Inside "bad"
    s ≡ "1" : Checked [4]
    s ≡ "2" : Checked true
    s ≡ "3" : Inside ⟨a: 1⟩
    Checked 4‿6
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
}
