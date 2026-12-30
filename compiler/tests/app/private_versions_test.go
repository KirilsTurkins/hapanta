package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const deferredWrites = `
counters ← ⟨cells: ℤ[7]⟩
snapshot ← ⟨keep: ∷ true, data: counters⟩
row ← ⟨i: ℤ, j: ℤ, k: ℤ⟩
state ← ⟨current: counters, changes: u8[·], history: u8[·]⟩

d∷counters Revise r∷row ←
    early ← {⍵ + 1}⌾_[r.i] d.cells
    first ← {⍵ + early[r.i]}⌾_[r.j] early
    next ← ⟨cells: first⟩
    r.k = 0 : ⟨keep: false, data: d⟩
    r.k = 1 : ⟨keep: true, data: next⟩
    more ← {⍵ + first[r.i]}⌾_[r.j] first
    more[r.j] > 99999 : ⟨keep: false, data: d⟩
    ⟨keep: true, data: ⟨cells: more⟩⟩

d∷counters Unchanged r∷row ← ⟨keep: true, data: d⟩

stream ← ⟨x: ℤ[·], y: ℤ[·], z: ℤ[·]⟩
s∷stream Accumulate ⟨d: initial, apply: Run⟩ ←
    n ← ≢ s.x
    p∷state Step i ←
        v ← ⟨i: s.x[i], j: s.y[i], k: s.z[i]⟩
        result ← p.current Run v
        ¬ result.keep : p ∪ ⟨history: (p.history , [0u8])⟩
        updates ← {⍵ + 1u8}⌾_[v.i] p.changes
        ⟨current: result.data, changes: updates, history: (p.history , [1u8])⟩
    start ← ⟨current: initial, changes: ([n] ▽ [0u8]), history: b""⟩
    start Step/ ⍳ n

Create ⟨operation: Rev⟩ ←
    Collect raw ←
        initial ← ⟨cells: ⊥ 7 ↑ raw⟩
        a ← ⊥ 7 ↓ raw
        i ← 3 × ⍳ ⌊ (≢ a) ÷ 3
        v ← ⟨x: a[i], y: a[i + 1], z: a[i + 2]⟩
        last ← v Accumulate ⟨d: initial, apply: Rev⟩
        ok ← ⍸ last.history ∊ 1u8‿2u8
        values ← (i64 ⍕ v.y[ok] + v.z[ok] × v.x[ok]).packed
        percent ← (i32 ⍕ ⌊ (100 × ok) ÷ ≢ last.history).packed
        ⟨data: last.current, edits: last.changes, history: last.history, accepted: ⟨value: values, at: percent⟩⟩
    Collect

Select ⟨fn: Revision⟩ ← Create ⟨operation: Revision⟩
Calculate ← Select ⟨fn: Revise⟩
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
result ← Calculate raw
check0 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print result.data.cells ≡ ⊥ check0
check1 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ result.edits) ≡ ⊥ check1
check2 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ result.history) ≡ ⊥ check2
check3 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ result.accepted.value) ≡ ⊥ check3
check4 ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print result.accepted.at ≡ check4
`

func TestPrivateVersions(t *testing.T) {
	env := installed(t)
	src := env.write(t, deferredWrites)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Collect  bound function, 3 private vector states, 4 reversible paths")
	bins := []string{env.build(t, src, "native"), env.build(t, src, "narrow", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(848))
	for _, n := range []int{8, 11, 45, 91, 287} {
		total := []int{1, 2, 3, 4, 5, 6, 7}
		raw := append([]int(nil), total...)
		changes, history := make([]int, n), make([]int, n)
		var values, percent []int
		for i := range n {
			a, b, k := rng.Intn(7), rng.Intn(7), rng.Intn(3)
			if i < 4 {
				a, b, k = 2, 2, i%3
			}
			// The expected vector comes from the signed 32-bit console reader.
			// Use the checked branch for large cells to keep the oracle in range.
			if k == 1 && total[a]+total[b] > 99999 {
				k = 2
			}
			raw = append(raw, a, b, k)
			next := append([]int(nil), total...)
			next[a]++
			next[b] += next[a]
			if k == 0 {
				continue
			}
			if k == 2 {
				next[b] += next[a]
				if next[b] > 99999 {
					continue
				}
			}
			total = next
			changes[a]++
			history[i] = 1
			values = append(values, b+k*a)
			percent = append(percent, 100*i/n)
		}
		var input strings.Builder
		for _, xs := range [][]int{raw, total, changes, history, values, percent} {
			for _, v := range xs {
				fmt.Fprintf(&input, "%d ", v)
			}
			input.WriteByte('\n')
		}
		for _, bin := range bins {
			env.success(t, bin, input.String(), "true\ntrue\ntrue\ntrue\ntrue")
		}
	}
	// Evidence of one supplied operation cannot be reused when the
	// same factory is passed a second implementation.
	mixed := strings.Replace(deferredWrites, "raw ← (u8", "Other ← Select ⟨fn: Unchanged⟩\nraw ← (u8", 1)
	mixed += "⎕ std.io.console.Print (Other raw).data.cells\n"
	excludeText(t, env.compiler(t, "explain", env.write(t, mixed), "--ir"), "Collect  bound function")
}
