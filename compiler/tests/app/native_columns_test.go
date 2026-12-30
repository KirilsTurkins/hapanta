package app

import "testing"

const columnMethods = `
SelectColumn d ←
    src ← d.items ∷ i32[·]
    where ← d.item ∷ i32[·]
    +/ src[where]
Changes data ←
    s Step i ←
        data.a[i] < s.level : s
        ⟨level: data.at[i], count: s.count + 1⟩
    result ← ⟨level: 0i32, count: 0⟩ Step/ ⍳ data.limit
    result.count
Execute d ←
    Work ← d.run
    Work d.args
`

// Both the names and argument values change on successive invocations.
// Test prefix keys, irrelevant fields, oversized rows and failed proofs.
func TestNativeColumns(t *testing.T) {
	plan := verifyCells(t, columnMethods+`
xs ← 12i32‿14i32‿8i32‿22i32
keys ← 0i32‿2i32‿1i32
small ← ⟨item: keys, items: xs, itema: false, it: 0⟩
large ← ⟨a: 1, b: 2, c: 3, d: 4, item: keys, items: xs, itema: true, it: true, z: true⟩
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: small⟩) ≡ 34i32
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: small⟩) ≡ 34i32
shift ← {⌽ ⍵}⌾_.items small
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: shift⟩) ≡ 44i32
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: shift⟩) ≡ 44i32
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: small⟩) ≡ 34i32
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: large⟩) ≡ 34i32
⎕ std.io.console.Print (Execute ⟨run: SelectColumn, args: ⟨item: 1 ↓ keys, items: 1 ↓ xs⟩⟩) ≡ 30i32
⎕ std.io.console.Print (Execute ⟨run: Changes, args: ⟨aa: 9, a: keys, limit: 3, at: xs⟩⟩) ≡ 1
⎕ std.io.console.Print (Execute ⟨run: Changes, args: ⟨limit: 0⟩⟩) ≡ 0
⎕ std.io.console.Print (Execute ⟨run: Changes, args: ⟨limit: 2, a: ¯1i32‿¯1i32⟩⟩) ≡ 0
⎕ std.io.console.Print (Execute ⟨run: Changes, args: ⟨limit: 3, a: keys, at: 1i32‿0i32‿1i32⟩⟩) ≡ 3
`, 11)
	requireText(t, plan, "SelectColumn  scalar method over borrowed arguments, direct column arguments", "Changes  scalar method over borrowed arguments, direct column arguments")
	compareFaults(t, columnMethods+`
Try i ←
    i ≡ "0" : SelectColumn ⟨item: [0i32], itemz: [7i32]⟩
    i ≡ "1" : SelectColumn ⟨item: [1i32], items: [7i32]⟩
    i ≡ "2" : SelectColumn ⟨item: [0i32], items: [7u32]⟩
    i ≡ "3" : Changes ⟨a: [1i32], at: [3i32], limit: 9223372036854775808⟩
    Changes ⟨a: 0i32‿1i32, at: [0i32], limit: 2⟩
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 5, "")
}

// Apply different functions to one live record and repeat each one
// in the same expression. A prior column layout cannot select a rule.
func TestRepeatedSlots(t *testing.T) {
	ir := verifyCells(t, columnMethods+`
Twice d ←
    Work ← d.run
    row ← d.args
    ⟨first: Work row, second: Work row⟩
Constant d ← "no columns"
Higher d ←
    s Step i ←
        d.a[i] ≤ s.level : s
        ⟨level: d.at[i], count: s.count + 1⟩
    result ← ⟨level: 0i32, count: 0⟩ Step/ ⍳ d.limit
    result.count
data ← ⟨a: 0i32‿1i32, at: 2i32‿4i32, limit: 2, items: 7i32‿8i32, item: 1i32‿0i32⟩
⎕ std.io.console.Print (Twice ⟨run: Changes, args: data⟩) ≡ ⟨first: 1, second: 1⟩
⎕ std.io.console.Print (Twice ⟨run: Constant, args: data⟩) ≡ ⟨first: "no columns", second: "no columns"⟩
⎕ std.io.console.Print (Twice ⟨run: SelectColumn, args: data⟩) ≡ ⟨first: 15i32, second: 15i32⟩
changed ← {¯1i32‿0i32 + 0i32 × ⍵}⌾_.at data
⎕ std.io.console.Print (Twice ⟨run: Changes, args: changed⟩) ≡ ⟨first: 2, second: 2⟩
⎕ std.io.console.Print (Twice ⟨run: Higher, args: changed⟩) ≡ ⟨first: 1, second: 1⟩
⎕ std.io.console.Print (Twice ⟨run: Changes, args: changed⟩) ≡ ⟨first: 2, second: 2⟩
short ← ⟨a: ¯1i32‿¯2i32, at: [3i32], limit: 2⟩
⎕ std.io.console.Print (Twice ⟨run: Changes, args: short⟩) ≡ ⟨first: 0, second: 0⟩
negative ← ⟨items: ¯2147483648i32‿2i32, item: 0i32‿1i32⟩
⎕ std.io.console.Print (Twice ⟨run: SelectColumn, args: negative⟩) ≡ ⟨first: ¯2147483646i32, second: ¯2147483646i32⟩
`, 8)
	requireText(t, ir, "Twice  local integer slots  calls=2, records=1", "Twice  caller recovery for monadic slots=")
}
