package app

import (
	"fmt"
	"strings"
	"testing"
)

// The high half of the packed capture is the environment size. Verify
// every ordinal in two independent environments. The final offsets also
// exceed the immediate field of an AArch64 ADD instruction.
func TestCaptureOffsets(t *testing.T) {
	env := installed(t)
	var source strings.Builder
	source.WriteString("Make seed ←\n")
	names := make([]string, 100)
	for i := range names {
		names[i] = fmt.Sprintf("v%d", i)
		fmt.Fprintf(&source, "    %s ← seed + %d\n", names[i], i)
	}
	fmt.Fprintf(&source, "    Read offset ← offset + %s\n    Read\n", strings.Join(names, "‿"))
	source.WriteString(`"Independent many-slot captures" ⊨
    First ← Make 7
    Second ← Make 9
    (First 2) ≡ 9 + ⍳ 100
    (Second 3) ≡ 12 + ⍳ 100
    (First 4) ≡ 11 + ⍳ 100
`)
	path := env.write(t, source.String())
	requireText(t, env.test(t, path, 1), "closure environments")
	env.test(t, path, 1, "--no-opt")
}

const slotEquations = `Rise d ←
    s Step j ← s + j
    d.base Step/ ⍳ d.n
Echo d ← d.base
Plus d ←
    F ← d.run
    x ← F d.input
    x + x
One d ←
    F ← d.run
    ⟨single: F d.input⟩
Doubled d ←
    F ← d.run
    x ← F d.input
    ⟨first: x, second: x⟩
Four d ←
    F ← d.run
    ⟨a: F d.input, b: F d.input, c: F d.input, d: F d.input⟩
Nested d ←
    F ← d.run
    x ← F d.input
    ⟨value: x × 3, size: ≢ d.input.table⟩
`

func TestCallSlots(t *testing.T) {
	plan := verifyCells(t, slotEquations+`

a ← ⟨run: Rise, input: ⟨base: ¯9, n: 10, table: 1‿2‿3⟩⟩
b ← ⟨run: Echo, input: ⟨base: 3‿4, table: [8]⟩⟩
c ← ⟨run: Rise, input: ⟨base: 9223372036854775807, n: 2, table: 4‿2⟩⟩
d ← ⟨run: Echo, input: ⟨base: "a⍳"⟩⟩
⎕ std.io.console.Print (Plus a) ≡ 72
⎕ std.io.console.Print (Plus b) ≡ 6‿8
⎕ std.io.console.Print (Plus c) ≡ 18446744073709551616
⎕ std.io.console.Print (One a) ≡ ⟨single: 36⟩
⎕ std.io.console.Print (Doubled a) ≡ ⟨first: 36, second: 36⟩
⎕ std.io.console.Print (Doubled b) ≡ ⟨first: 3‿4, second: 3‿4⟩
⎕ std.io.console.Print (Four c) ≡ ⟨a: 9223372036854775808, b: 9223372036854775808, c: 9223372036854775808, d: 9223372036854775808⟩
⎕ std.io.console.Print (Four d) ≡ ⟨a: "a⍳", b: "a⍳", c: "a⍳", d: "a⍳"⟩
⎕ std.io.console.Print (Nested b) ≡ ⟨value: 9‿12, size: 1⟩
⎕ std.io.console.Print (Nested c) ≡ ⟨value: 27670116110564327424, size: 2⟩
`, 10)
	requireText(t, plan, "Rise  scalar method over borrowed arguments",
		"Plus  local integer slots  calls=1, records=0",
		"One  local integer slots  calls=1, records=1",
		"Doubled  local integer slots  calls=1, records=1",
		"Four  local integer slots  calls=4, records=1",
		"Nested  local integer slots  calls=1, records=1")

	compareFaults(t, slotEquations+`

Bad "0" ← ⟨run: Echo, input: ⟨base: "a"⟩⟩
Bad "1" ← ⟨run: Rise, input: ⟨base: 2⟩⟩
⎕ Main env ⇐
    entered ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Plus Bad env.argv[0]
`, 2, "program.hap")
}
