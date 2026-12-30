package app

import (
	"fmt"
	"testing"
)

// A method can keep private storage even when the only escaping value
// is a scalar. Reusing the same closure must start each state afresh.
func TestStorageMethods(t *testing.T) {
	env := installed(t)
	src := env.write(t, powers+`
Total d ←
    groups ← d.labels ∷ i32[·]
    values ← d.counts ∷ i32[·]
    ⌈/ groups (+/)⌸ values
Rows d ←
    values ← d.counts ∷ i32[·]
    ⍸ values > 2i32
Use d ←
    Read ← d.op
    Read d.input
v ← ⎕ std.io.console.ReadI32 ⟨⟩
first ← ⟨labels: 2i32‿1i32‿2i32, counts: 3 ↑ v⟩
second ← ⟨labels: 1i32‿1i32, counts: 3 ↓ v⟩
third ← ⟨labels: ¯1i32‿9i32‿¯1i32, counts: ¯5i32‿¯2i32‿13i32⟩
⎕ std.io.console.Print Use ⟨op: Total, input: first⟩
⎕ std.io.console.Print Use ⟨op: Total, input: second⟩
⎕ std.io.console.Print Use ⟨op: Total, input: third⟩
⎕ std.io.console.Print Use ⟨op: Total, input: first⟩
⎕ std.io.console.Print (Use ⟨op: Rows, input: first⟩) ≡ 0‿2
⎕ std.io.console.Print Use ⟨op: Orbit, input: ⟨seed: 1i32, count: 4, table: 2i32‿0i32‿1i32⟩⟩
`)
	const detail = "  scalar method over borrowed arguments"
	for i, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		plan := env.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
		if i < 2 {
			requireText(t, plan, "Total"+detail, "Orbit"+detail)
			excludeText(t, plan, "Rows"+detail)
		} else {
			excludeText(t, plan, detail)
		}
		exe := env.build(t, src, fmt.Sprintf("private%d", i), flags...)
		env.success(t, exe, "3 2 4 5 6\n", "7\n11\n8\n7\ntrue\n0")
	}
}
