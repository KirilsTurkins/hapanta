package app

import (
	"fmt"
	"strings"
	"testing"
)

// Accept a few named amounts as well as decimal inputs. Keep the
// multi-branch readers out of line so the tests exercise binding reuse.
const namedAmounts = `Read x ←
    x ≡ "zero" : 0
    x ≡ "one" : 1
    x ≡ "two" : 2
    x ≡ "three" : 3
    (ℤ std.math.number.Parse x).number
`

// The four direct calls can decline independently. Later allocations
// must preserve the early slots and the names' original value pairing.
func testRecordCallGroups(t *testing.T) {
	const ops = namedAmounts + `Number x ← (ℤ std.math.number.Parse x).number
Amounts row ←
    ⟨a: Number row[0], b: Number row[1], c: Number row[2], d: Number row[3]⟩
Invoice words ←
    ⟨name: words[1], amount: Read words[0], units: Read words[2],
        longδkey: Read words[3], year: Read words[4], notes: words[5], scale: 100⟩
Direct x ←
    x ≡ 0 : ⟨status: "empty"⟩
    x ≡ 1 : ⟨status: "one", data: [x]⟩
    x ≡ 2 : ⟨status: "two", data: 2‿3⟩
    x ≡ 3 : ⟨status: "three", data: x + 7⟩
    x ≡ 4 : ⟨status: "four", data: x + 11⟩
    ⟨status: "other", data: x + 16⟩
Table x ← ⟨left: Direct x, b: Direct 5, total: x, c: Direct 3, right: Direct 1⟩
⎕ Stored x ←
    data ← Table x
    _ ← ⎕ std.io.console.Print data.right.status ≡ "one"
    data
Boundary item ←
    Work ← item.work
    x ← item.x
    ⟨z: x, a: Work x, b: x, c: Work x, d: x⟩
`
	var code strings.Builder
	code.WriteString(ops)
	n := 0
	for i := -32; i < 32; i++ {
		raw := fmt.Sprint(i)
		signed := strings.ReplaceAll(raw, "-", "¯")
		fmt.Fprintf(&code, "⎕ std.io.console.Print (Invoice %q‿\"Δ\"‿%q‿\"73\"‿\"2026\"‿\"\") ≡ ⟨name: \"Δ\", amount: %s, longδkey: 73, year: 2026, units: %d, notes: \"\", scale: 100⟩\n", raw, fmt.Sprint(32+i), signed, 32+i)
		n++
	}
	code.WriteString(`⎕ std.io.console.Print (Invoice "one"‿"item"‿"two"‿"zero"‿"three"‿"").units ≡ 2
⎕ std.io.console.Print (Amounts "2"‿"4"‿"7"‿"11") ≡ ⟨a: 2, b: 4, c: 7, d: 11⟩
⎕ std.io.console.Print (Table 4).left.data ≡ 15
⎕ std.io.console.Print (Table 7).b.data ≡ 21
⎕ std.io.console.Print (Table 2).c.data ≡ 10
⎕ std.io.console.Print (Table 0).total ≡ 0
stored ← ⎕ Stored 1
⎕ std.io.console.Print stored.left.status ≡ "one"
reply ← Boundary ⟨work: Direct, x: 2⟩
⎕ std.io.console.Print reply.a.data ≡ 2‿3
⎕ std.io.console.Print reply.c.status ≡ "two"
`)
	plan := verifyCellModes(t, code.String(), n+10, cpuModes)
	requireText(t, plan, "Invoice  grouped wide records=1", "Invoice  direct machine calls=4", "Invoice  reused call bindings=3",
		"Amounts  reused inline environments=3")
	excludeText(t, plan, "Boundary  grouped wide records=")
	compareFaults(t, ops+`Bad n ←
    n ≡ "0" : Invoice "7"‿"item"‿"oops"‿"3"‿"5"‿""
    n ≡ "1" : Invoice "7"‿"item"‿"8"‿"3"
    n ≡ "2" : Invoice "7"‿"item"‿"8"‿"3"‿"oops"‿""
    Invoice "oops"‿"item"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, ".hap:")
}
