package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const vectorReturns = `
Chosen data ←
    x ← data ∷ i32[·]
    at ← ⍸ x ≠ 0i32
    ⟨index: at, word: x[at], count: ≢ at⟩
Step x ←
    x = 0i32 : 4i32
    3i32 + x
Advance xs ← Step¨ (xs ∷ i32[·])
Difference x ←
    y ← x ∷ i32[·]
    a Gap b ← (⊥ a) - ⊥ b
    y Gap¨ ⌽ y
a Offset b ← (⊥ a) - ⊥ b
Distance data ←
    a ← data.x ∷ i32[·]
    b ← data.y ∷ i32[·]
    a Offset¨ b
`

func TestVectorResults(t *testing.T) {
	env := installed(t)
	src := env.write(t, vectorReturns+`
x ← ⎕ std.io.console.ReadI32 ⟨⟩
items ← Chosen x
⎕ std.io.console.Print items.count
⎕ std.io.console.Print items.index ≡ ⍸ x ≠ 0i32
⎕ std.io.console.Print items.word ≡ x[items.index]
⎕ std.io.console.Print ⊥ +/ Advance x
⎕ std.io.console.Print (Distance ⟨x: x, y: ⌽ x⟩) ≡ Difference x
⎕ std.io.console.Print items.word ≡ x[items.index]
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Chosen  native vector result", "Advance  native vector result", "Distance  native vector result")
	rng := rand.New(rand.NewSource(91921))
	exes := []string{env.build(t, src, "native"), env.build(t, src, "source", "--no-opt")}
	for _, n := range []int{1, 2, 7, 8, 19, 128, 4096} {
		kept, sum := 0, 0
		var line strings.Builder
		for i := 0; i < n; i++ {
			x := rng.Intn(15) - 7
			if i%4 == 0 {
				x = 0
			}
			if x != 0 {
				kept++
				sum += x + 3
			} else {
				sum += 4
			}
			fmt.Fprintf(&line, "%d ", x)
		}
		for _, exe := range exes {
			env.success(t, exe, line.String()+"\n", fmt.Sprintf("%d\ntrue\ntrue\n%d\ntrue\ntrue", kept, sum))
		}
	}
	compareFaults(t, vectorReturns+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Advance 13i32‿1i32‿2147483647i32
`, 1, "overflow")
}
