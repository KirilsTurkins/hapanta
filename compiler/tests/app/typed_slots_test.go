package app

import "testing"

const typedEquations = slotEquations + `
PickCells d ←
    src ← d.values ∷ i32[·]
    ids ← d.where ∷ i32[·]
    +/ src[ids]
Below d ←
    v ← d.values ∷ i32[·]
    k ← d.keys ∷ i32[·]
    +/ v[k < 5i32]
Over d ←
    v ← d.values ∷ i32[·]
    ≢ ⍸ 7i32 < v × v
d ← ⟨values: ¯9i32‿2i32‿3i32‿1i32‿2i32‿3i32‿4i32‿5i32‿6i32, keys: 0i32‿1i32‿0i32‿3i32‿6i32‿7i32‿8i32‿9i32‿9i32, where: 1i32‿0i32‿0i32⟩
`

func TestTypedSlots(t *testing.T) {
	plan := verifyCells(t, typedEquations+`
a ← ⟨run: PickCells, input: d⟩
b ← ⟨run: Below, input: d⟩
c ← ⟨run: Over, input: d⟩
⎕ std.io.console.Print (Plus a) ≡ ¯32i32
⎕ std.io.console.Print (Plus b) ≡ ¯6i32
⎕ std.io.console.Print (One a) ≡ ⟨single: ¯16i32⟩
⎕ std.io.console.Print (Doubled b) ≡ ⟨first: ¯3i32, second: ¯3i32⟩
⎕ std.io.console.Print (Four b) ≡ ⟨a: ¯3i32, b: ¯3i32, c: ¯3i32, d: ¯3i32⟩
⎕ std.io.console.Print (Plus c) ≡ 12
⎕ std.io.console.Print (One c) ≡ ⟨single: 6⟩
⎕ std.io.console.Print (One ⟨run: Below, input: ⟨values: [¯7i32], keys: [1i32]⟩⟩) ≡ ⟨single: ¯7i32⟩
`, 8)
	requireText(t, plan, "PickCells  scalar method over borrowed arguments",
		"Below  scalar method over borrowed arguments", "Over  scalar method over borrowed arguments",
		"Plus  local integer slots  calls=1, records=0", "Four  local integer slots  calls=4, records=1")

	compareFaults(t, typedEquations+`
Bad "0" ← ⟨run: PickCells, input: ⟨values: [1073741824i32], where: [0i32]⟩⟩
Bad "1" ← ⟨run: Below, input: ⟨values: ¯200000000i32‿¯200000000i32‿¯200000000i32‿¯200000000i32‿¯200000000i32‿¯200000000i32‿¯200000000i32‿¯200000000i32, keys: 0i32‿0i32‿0i32‿0i32‿0i32‿0i32‿0i32‿0i32⟩⟩
⎕ Main env ⇐
    entered ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Plus Bad env.argv[0]
`, 2, "overflow")
}
