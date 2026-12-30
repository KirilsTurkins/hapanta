package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const conservedStep = `Rebalance raw ←
    base ← ⊥ 11 ↑ raw
    data ← ⊥ 11 ↓ raw
    n ← ⌊ (≢ data) ÷ 4
    s Step j ←
        i ← data[4 × j]
        k ← 8 + 3 ∣ data[1 + 4 × j]
        a ← data[2 + 4 × j]
        b ← data[3 + 4 × j]
        before ← s.cells
        carry ← {⍵ + a + b}⌾_[k] before
        carry[k] < a : s ∪ ⟨count: s.count - 1⟩
        middle ← {⍵ - a}⌾_[k] carry
        update ← {113 ∣ ⍵ + a}⌾_[i] middle
        update[k] < b : s
        cells ← {⍵ - b}⌾_[k] update
        ⟨cells: cells, count: s.count + 1⟩
    start ← ⟨cells: base, count: 0⟩
    start Step/ ⍳ n
`
const applyConservedStep = `raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
result ← Rebalance raw
⎕ std.io.console.Print result.cells
⎕ std.io.console.Print result.count
`

func TestConservedCells(t *testing.T) {
	env := installed(t)
	src := env.write(t, conservedStep+applyConservedStep)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "conserved private cells, writes=3, resolved comparisons=2", "private p1  ℤ  capacity 11")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "ordinary", "--no-opt")}
	rng := rand.New(rand.NewSource(542))
	for _, n := range []int{1, 2, 7, 111, 1251} {
		for _, collide := range []bool{false, true} {
			var cells [11]int
			for i := range cells {
				cells[i] = rng.Intn(256)
			}
			var in strings.Builder
			for _, x := range cells {
				fmt.Fprintf(&in, "%d ", x)
			}
			count := 0
			for j := range n {
				i, key, a, b := rng.Intn(8), rng.Intn(256), rng.Intn(256), rng.Intn(256)
				k := 8 + key%3
				if collide && (j == n-1 || j%7 == 6) {
					// With an alias the remainder can invalidate the
					// second comparison and the whole step rolls back.
					i = k
					if j == n-1 {
						b = 255
					}
				}
				fmt.Fprintf(&in, "%d %d %d %d ", i, key, a, b)
				step := cells
				step[k] += a + b
				step[k] -= a
				step[i] = (step[i] + a) % 113
				if step[k] >= b {
					step[k] -= b
					cells = step
					count++
				}
			}
			in.WriteByte('\n')
			for _, exe := range exes {
				env.success(t, exe, in.String(), fmt.Sprintf("%v\n%d", cells, count))
			}
		}
	}

	// One unbalanced path, a visible temporary value, a comparison
	// of unknown outcome, or a changing key each invalidate the proof.
	for _, edit := range [][2]string{
		{"{⍵ - b}", "{⍵ - a}"},
		{"s.count + 1", "s.count + middle[k]"},
		{"carry[k] < a", "carry[k] < 123"},
		{"{⍵ - b}⌾_[k]", "{⍵ - b}⌾_[i]"},
	} {
		changed := strings.Replace(conservedStep, edit[0], edit[1], 1)
		p := env.write(t, changed+applyConservedStep)
		excludeText(t, env.compiler(t, "explain", p, "--ir"), "conserved private cells")
	}
	compareFaults(t, conservedStep+`
Bad "0" ← 11u8‿0u8‿25u8‿26u8
Bad "1" ← 1u8‿2u8‿8u8‿11u8‿244u8‿2u8‿3u8‿4u8
⎕ Main env ⇐
    ⎕ std.io.console.Print Rebalance b"abcdefghijk" , Bad env.argv[0]
`, 2, "outside axis")
}
