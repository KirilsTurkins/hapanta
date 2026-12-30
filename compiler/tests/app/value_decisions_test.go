package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

func testByteDecisions(t *testing.T) {
	// All byte values, reversed comparisons, wrapping intervals, ignored
	// bits, sparse sets with 0 and 255, and empty or complete truth sets.
	const program = `Digit x ←
    (48u8 ≤ x) ∧ x ≤ 57u8 : "1"
    "0"
Ends x ←
    (x < 7u8) ∨ (x ≥ 249u8) : "1"
    "0"
Cases x ←
    x ∊ b"Aa" : "1"
    "0"
Sparse x ←
    (x = 0u8) ∨ (127u8 = x) ∨ x = 255u8 : "1"
    "0"
Many x ←
    ¬ ((x ∊ b"gR-") ∨ (x = 0u8) ∨ ((40u8 < x) ∧ x < 44u8)) : "1"
    "0"
All x ←
    (x < 3u8) ∨ x ≥ 3u8 : "1"
    "0"
None x ←
    (x = 7u8) ∧ x ≠ 7u8 : "1"
    "0"
Different p ←
    (p.a < 5u8) ∨ p.b > 11u8 : "1"
    "0"
Observe x ←
    a ← x < 16u8
    a ∨ x > 200u8 : a
    false
Evaluate line ←
    value ← (std.bytes.Unhex line).bytes[0]
    other ← Different ⟨a: value, b: 0u8⟩
    keep ← Observe value
    keep ≢ (value < 16u8) : ↯ "lost flag"
    (Digit value) , (Ends value) , (Cases value) , (Sparse value) , (Many value) , (All value) , (None value) , other
`
	var inputs, want []string
	for i := range 256 {
		inputs = append(inputs, hex.EncodeToString([]byte{byte(i)}))
		var out strings.Builder
		for _, yes := range []bool{
			i >= 48 && i <= 57, i < 7 || i >= 249, i == 65 || i == 97, i == 0 || i == 127 || i == 255,
			!(strings.IndexByte("gR-", byte(i)) >= 0 || i == 0 || i > 40 && i < 44),
			true, false, i < 5,
		} {
			if yes {
				out.WriteByte('1')
			} else {
				out.WriteByte('0')
			}
		}
		want = append(want, out.String())
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Digit", "Ends", "Cases"} {
		requireText(t, plan, name+"  byte range guards=1", name+"  direct comparison branches=")
	}
	for _, name := range []string{"Sparse", "Many", "All", "None"} {
		requireText(t, plan, name+"  byte set guards=1")
	}
	for _, name := range []string{"Different", "Observe"} {
		excludeText(t, plan, name+"  byte range guards=", name+"  byte set guards=")
	}
	t.Logf("verified %d inputs in %d modes", len(inputs), len(cpuModes))

	compareFaults(t, `Run x ←
    (x < 2u8) ∨ (x = 3u8) ∨ x ≥ 24u8 : 7
    9
Keep x ←
    x ∊ b"Aa" : 11
    12
Guard i ←
    i ≡ "0" : Run b""
    i ≡ "1" : Run [3u8]
    i ≡ "2" : Run b"xy"
    i ≡ "3" : Keep b"a"
    Run "text"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Guard env.argv[0]
`, 5, "program.hap")
}

// Negation can disappear into a branch, including a branch on a mask
// that needs a scalar check. A returned or saved value must survive.
func testTruthBranches(t *testing.T) {
	var program strings.Builder
	program.WriteString(`Raw x ←
    x : 1
    0
Inverse x ←
    ¬ x : 1
    0
Odd x ←
    ¬ ¬ ¬ x : 1
    0
Even x ←
    ¬ ¬ x : 1
    0
Either x ←
    (x ≡ 1) ∨ x ≡ 2 : 1
    0
Both x ←
    (x ≢ 1) ∧ x ≢ 2 : 1
    0
Inside x ←
    (x ≥ 0) ∧ x ≤ 1 : 1
    0
Outside x ←
    (x < 0) ∨ x > 1 : 1
    0
Reverse x ←
    ¬ (x < 0) ∨ x > 1 : 1
    0
Keep x ←
    b ← ¬ x
    b : b
    true
⎕ Held x ←
    b ← ¬ x
    _ ← ⎕ std.io.console.Print b ≡ ¬ x
    b : 1
    0
⎕ Visit x ←
    after ← ⎕ Held x
    ⎕ std.io.console.Print after ≡ Inverse x
`)
	count := 0
	check := func(expr string, want bool) {
		result := 0
		if want {
			result = 1
		}
		fmt.Fprintf(&program, "⎕ std.io.console.Print (%s) ≡ %d\n", expr, result)
		count++
	}
	for _, flag := range []bool{false, true} {
		for _, name := range []string{"Raw", "Inverse", "Odd", "Even"} {
			check(fmt.Sprintf("%s %t", name, flag), flag != (name == "Inverse" || name == "Odd"))
		}
		fmt.Fprintf(&program, "⎕ std.io.console.Print Keep %t\n⎕ Visit %t\n", flag, flag)
		count += 3
	}
	for _, x := range []int{-2, -1, 0, 1, 2, 3} {
		n := strings.ReplaceAll(fmt.Sprint(x), "-", "¯")
		check("Either "+n, x == 1 || x == 2)
		check("Both "+n, x != 1 && x != 2)
		check("Inside "+n, x >= 0 && x <= 1)
		check("Outside "+n, x < 0 || x > 1)
		check("Reverse "+n, x >= 0 && x <= 1)
	}
	plan := verifyCells(t, program.String(), count)
	for _, name := range []string{"Raw", "Inverse", "Odd", "Even"} {
		requireText(t, plan, name+"  direct truth branches=1")
	}
	excludeText(t, plan, "Keep  direct truth branches=", "Held  direct truth branches=")
	// The true and false words share a low tag with other immediates.
	// None of those or a flag vector can take the shortcut.
	compareFaults(t, `Bad x ←
    ¬ x : 1
    0
Mask x ←
    ¬ (x < 0) ∨ x > 1 : 1
    0
Plain x ←
    x : 1
    0
Pick mode ←
    mode ≡ "0" : Bad [true]
    mode ≡ "1" : Bad true‿false
    mode ≡ "2" : Bad 4
    mode ≡ "3" : Plain ⟨⟩
    mode ≡ "4" : Plain 12u8
    mode ≡ "5" : Mask [1]
    mode ≡ "6" : Mask 1‿3
    Plain "false"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Pick env.argv[0]
`, 8, "program.hap")
}
