package app

import (
	"strings"
	"testing"
)

// Use verb values to exercise the leaf's own ABI even when direct
// callers can inline this equation. Test both operand orders, a tagged
// false result, a miss that allocates scratch, and ordinary recovery.
func testPrimitiveLeaves(t *testing.T) {
	const helpers = `a Minus b ← a - b
a Back b ← b - a
a Twin b ← a ≡ b
ValueOf x ← x.longMemberKeyForLeaf
Flip x ← ⌽ x
LastOf a ← a[¯1]
Amount x ← ≢ x
Packed x ← ⊤ x
Constant _ ← 37
Items _ ← "α"‿"β"‿"δ"
Work task ←
    F ← task.fn
    F task.data
Pair task ←
    F ← task.fn
    task.a F task.b
Chain x ← ≢ ⌽ x
⎕ Issue task ←
    _ ← ⎕ std.io.console.Print "entered"
    Work task
`
	const program = helpers + `⎕ std.io.console.Print 9 ≡ Pair ⟨fn: Minus, a: 12, b: 3⟩
⎕ std.io.console.Print ¯9 ≡ Pair ⟨fn: Back, a: 12, b: 3⟩
⎕ std.io.console.Print 8‿11 ≡ Pair ⟨fn: Back, a: 2, b: 10‿13⟩
⎕ std.io.console.Print 1152921504606846976 ≡ Pair ⟨fn: Minus, a: 1152921504606846975, b: ¯1⟩
⎕ std.io.console.Print false ≡ Pair ⟨fn: Twin, a: 1, b: 2⟩
⎕ std.io.console.Print true ≡ Pair ⟨fn: Twin, a: "λ", b: "λ"⟩
⎕ std.io.console.Print false ≡ Work ⟨fn: ValueOf, data: ⟨longMemberKeyForLeaf: false⟩⟩
⎕ std.io.console.Print b"cba" ≡ Work ⟨fn: Flip, data: b"abc"⟩
⎕ std.io.console.Print "β" ≡ Work ⟨fn: LastOf, data: "α"‿"β"⟩
⎕ std.io.console.Print 42 ≡ Work ⟨fn: LastOf, data: 22‿42⟩
⎕ std.io.console.Print 4 ≡ Work ⟨fn: Amount, data: b"abcd"⟩
⎕ std.io.console.Print (⊤ "α") ≡ Work ⟨fn: Packed, data: "α"⟩
⎕ std.io.console.Print 37 ≡ Work ⟨fn: Constant, data: 2⟩
⎕ std.io.console.Print "α"‿"β"‿"δ" ≡ Work ⟨fn: Items, data: 4⟩
⎕ std.io.console.Print 3 ≡ Chain 1‿2‿3
reply ← ⎕ Issue ⟨fn: ValueOf, data: ⟨longMemberKeyForLeaf: 18446744073709551625⟩⟩
⎕ std.io.console.Print reply ≡ 18446744073709551625
`
	app := source(t, program)
	want := strings.Fields(strings.Repeat("true ", 15) + "entered true")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	plan := run(t, "explain", app, "--ir")
	for _, name := range []string{"Minus", "Back", "Twin", "ValueOf", "Flip", "Amount", "LastOf"} {
		requireText(t, plan, name+"  primitive tail transfers=1", name+"  native temporary values slots=0")
	}
	requireText(t, plan, "Constant  direct literal returns=1", "Items  direct literal returns=1")
	for _, name := range []string{"Work", "Pair", "Chain", "Issue"} {
		excludeText(t, plan, name+"  primitive tail transfers=", name+"  native temporary values slots=0")
	}
	compareFaults(t, helpers+`Bad n ←
    n ≡ "0" : Work ⟨fn: ValueOf, data: ⟨other: 2⟩⟩
    n ≡ "1" : Work ⟨fn: LastOf, data: b""⟩
    n ≡ "2" : Pair ⟨fn: Minus, a: 0u8, b: 1u8⟩
    Pair ⟨fn: Back, a: 1‿2, b: 1‿2‿3⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}
