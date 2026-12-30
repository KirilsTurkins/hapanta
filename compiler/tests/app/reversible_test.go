package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const branchingEdits = `
Edit raw ←
    initial ← ⊥ 5 ↑ raw
    data ← ⊥ 5 ↓ raw
    count ← ⌊ (≢ data) ÷ 3
    state Step t ←
        i ← data[3 × t]
        j ← data[1 + 3 × t]
        k ← data[2 + 3 × t]
        old ← state.data
        early ← {113 ∣ 1 + ⍵}⌾_[i] old
        later ← {113 ∣ ⍵ + early[i]}⌾_[j] early
        other ← {113 ∣ ⍵ + later[j]}⌾_[i] old
        seen ← state.total + other[i] + old[i] + early[j] + later[i] + other[j]
        k = 0 : state ∪ ⟨total: seen⟩
        k = 1 : ⟨data: early, total: seen, bytes: (state.bytes , [9u8])⟩
        k = 2 : ⟨data: other, total: seen, bytes: (state.bytes , [8u8])⟩
        ⟨data: later, total: seen, bytes: (state.bytes , [7u8])⟩
    start ← ⟨data: initial, total: 0, bytes: b""⟩
    start Step/ ⍳ count
`

func TestReversiblePaths(t *testing.T) {
	env := installed(t)
	main := `
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
result ← Edit raw
cells ← ⎕ std.io.console.ReadI32 ⟨⟩
seen ← ⎕ std.io.console.ReadI32 ⟨⟩
events ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print result.data ≡ ⊥ cells
⎕ std.io.console.Print result.total = ⊥ seen[0]
⎕ std.io.console.Print (⊥ result.bytes) ≡ ⊥ events
`
	src := env.write(t, branchingEdits+main)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Edit  2 private vector states, 4 reversible paths")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "ordinary", "--no-opt")}
	rng := rand.New(rand.NewSource(8876))
	for _, n := range []int{4, 5, 111, 2003} {
		cells := [5]int{111, 112, 23, 98, 2}
		data := append([]int(nil), cells[:]...)
		sum := 0
		events := []int{}
		for z := range n {
			i, j, k := rng.Intn(5), rng.Intn(5), rng.Intn(4)
			if z < 4 {
				i, j, k = 1, 1, z
			}
			data = append(data, i, j, k)
			early := cells
			early[i] = (early[i] + 1) % 113
			later := early
			later[j] = (later[j] + early[i]) % 113
			other := cells
			other[i] = (other[i] + later[j]) % 113
			sum += other[i] + cells[i] + early[j] + later[i] + other[j]
			if k != 0 {
				events = append(events, 10-k)
				cells = [][5]int{cells, early, other, later}[k]
			}
		}
		var input strings.Builder
		for _, xs := range [][]int{data, cells[:], {sum}, events} {
			for _, x := range xs {
				fmt.Fprintf(&input, "%d ", x)
			}
			input.WriteByte('\n')
		}
		for _, exe := range exes {
			env.success(t, exe, input.String(), "true\ntrue\ntrue")
		}
	}
	compareFaults(t, branchingEdits+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Edit 0u8‿1u8‿2u8‿3u8‿4u8‿1u8‿1u8‿3u8‿2u8‿5u8‿0u8
`, 1, "index")
}
