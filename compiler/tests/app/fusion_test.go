package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const fusedColumns = `
Columns data ←
    x ← ⊥ (data ∷ i32[·])
    at ← ⍸ x ≠ 0
    v ← x[at]
    a ← (u8 ⍕ v).packed
    b ← (i32 ⍕ 2 + at).packed
    c ← (i64 ⍕ at + v × v).packed
    ⟨index: at, first: a, pair: ⟨second: b, third: c⟩⟩

Indirect data ←
    x ← ⊥ (data ∷ i32[·])
    at ← ⍸ x ≠ 0
    y ← x[at]
    v ← x[y]
    a ← (i32 ⍕ v).packed
    b ← (i32 ⍕ 1 + v × y).packed
    ⟨first: a, second: b⟩
`

func TestFusedColumns(t *testing.T) {
	env := installed(t)
	src := env.write(t, fusedColumns+`
raw ← ⎕ std.io.console.ReadI32 ⟨⟩
cols ← Columns raw
other ← Indirect raw
expected0 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print cols.index ≡ ⊥ expected0
expected1 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ cols.first) ≡ ⊥ expected1
expected2 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print cols.pair.second ≡ expected2
expected3 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ cols.pair.third) ≡ ⊥ expected3
expected4 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print other.first ≡ expected4
expected5 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print other.second ≡ expected5
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Columns  native vector result, 4 fused column maps over stable selection", "Indirect  native vector result, 3 fused column maps over stable selection")
	bins := []string{env.build(t, src, "native"), env.build(t, src, "source", "--no-opt")}
	rng := rand.New(rand.NewSource(56729))
	for _, n := range []int{2, 11, 100, 257, 4096, 9001} {
		x := make([]int, n)
		var lines [7]strings.Builder
		for i := range x {
			if i == 0 || (n != 4096 && i%3 != 0) {
				x[i] = 1 + rng.Intn(min(n-1, 255))
			}
			fmt.Fprintf(&lines[0], "%d ", x[i])
		}
		for i, y := range x {
			if y != 0 {
				for j, v := range []int{i, y, 2 + i, i + y*y, x[y], 1 + x[y]*y} {
					fmt.Fprintf(&lines[j+1], "%d ", v)
				}
			}
		}
		var in strings.Builder
		for j := range lines {
			in.WriteString(lines[j].String())
			in.WriteByte('\n')
		}
		for _, exe := range bins {
			env.success(t, exe, in.String(), "true"+strings.Repeat("\ntrue", 5))
		}
	}
	compareFaults(t, fusedColumns+`
⎕ Main env ⇐
    env.argv[0] ≡ "0" : ⎕ std.io.console.Print Columns 0i32‿255i32‿0i32‿256i32
    ⎕ std.io.console.Print Indirect 0i32‿1i32‿2i32‿4i32
`, 2, "")
}
