package app

import (
	"fmt"
	"strings"
	"testing"
)

func testRepeatedSelections(t *testing.T) {
	const ops = namedAmounts + `shift Raised x ←
    x ≡ "same" : shift
    x ≡ "next" : shift + 1
    x ≡ "previous" : shift - 1
    x ≡ "double" : shift × 2
    shift + (ℤ std.math.number.Parse x).number
Mixed row ←
    a ← Read row[0]
    b ← 2 Raised row[1]
    c ← Read row[2]
    d ← 4 Raised row[3]
    e ← Read row[4]
    ⟨a: a, b: b, c: c, d: d, e: e⟩
⎕ Boundary row ←
    a ← Read row[0]
    _ ← ⎕ std.io.console.Print a ≡ 5
    b ← Read row[1]
    a + b
Single row ←
    first ← Read row[0]
    first = 0 : 7
    Read row[1]
Typed x∷text ←
    x ≡ "a" : 11
    x ≡ "b" : 12
    x ≡ "c" : 13
    x ≡ "d" : 14
    x ≡ "e" : 15
    x ≡ "f" : 16
    0
Different row ←
    a ← Typed row.a
    b ← Typed row.b
    ⟨a: a, b: b⟩
`
	var tests strings.Builder
	tests.WriteString(ops)
	for n := 0; n < 40; n++ {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print (Mixed %q‿%q‿%q‿%q‿%q) ≡ ⟨a: %d, b: %d, c: %d, d: %d, e: %d⟩\n", fmt.Sprint(n), fmt.Sprint(n+1), fmt.Sprint(n+2), fmt.Sprint(n+3), fmt.Sprint(n+4), n, n+3, n+2, n+7, n+4)
	}
	tests.WriteString(`⎕ std.io.console.Print (Mixed "1152921504606846976"‿"10"‿"21"‿"8"‿"42").a ≡ 1152921504606846976
⎕ std.io.console.Print (Mixed "1"‿"2"‿"3"‿"4"‿"1152921504606846976").e ≡ 1152921504606846976
⎕ std.io.console.Print (Mixed "one"‿"same"‿"two"‿"next"‿"three") ≡ ⟨a: 1, b: 2, c: 2, d: 5, e: 3⟩
⎕ std.io.console.Print (Mixed "zero"‿"previous"‿"0"‿"double"‿"0") ≡ ⟨a: 0, b: 1, c: 0, d: 8, e: 0⟩
⎕ std.io.console.Print (Single "0"‿"bad") ≡ 7
⎕ std.io.console.Print (Single "1"‿"8") ≡ 8
⎕ std.io.console.Print (Different ⟨a: "c", b: "f"⟩) ≡ ⟨a: 13, b: 16⟩
sum ← ⎕ Boundary "5"‿"17"
⎕ std.io.console.Print sum ≡ 22
`)
	plan := verifyCellModes(t, tests.String(), 49, cpuModes)
	requireText(t, plan, "Mixed  reused call bindings=3")
	excludeText(t, plan, "Boundary  reused call bindings=", "Single  reused call bindings=", "Different  reused call bindings=")
	compareFaults(t, ops+`Invalid n ←
    n ≡ "0" : Mixed "bad"‿"1"‿"2"‿"3"‿"4"
    n ≡ "1" : Mixed "0"‿"1"‿"bad"‿"3"‿"4"
    n ≡ "2" : Mixed "0"‿"1"‿"2"‿"bad"‿"4"
    n ≡ "3" : Mixed "0"‿"1"‿"2"‿"3"‿"bad"
    Different ⟨a: "d", b: 7⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Invalid env.argv[0]
`, 5, ".hap:")
}
