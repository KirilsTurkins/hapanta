package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestTypedMix(t *testing.T) {
	t.Run("rows", testMixRows)
	t.Run("forms", testMixForms)
	t.Run("matrices", testMixMatrices)
	t.Run("faults", testMixFaults)
}

func testMixRows(t *testing.T) {
	env := installed(t)
	path := env.write(t, `∷schema Make boxes ← schema ↑ boxes
∷schema Backwards boxes ← schema ↑ ⌽ boxes
cells ← (⊂ 1‿2)‿(⊂ 3‿4)
matrix ← [1‿2 ⋄ 3‿4]
"Static and computed schemas produce the same dense matrix" ⊨
    (ℤ[·,2] ↑ cells) ≡ ⟨mixed: matrix⟩
    (ℤ[2,·] Make cells) ≡ ⟨mixed: matrix⟩
    (ℤ[2,2] Backwards cells) ≡ ⟨mixed: ⌽ matrix⟩
    info ← ⍰ matrix
    info.element ≡ ℤ
    info.element[3] ≡ ℤ[3]
    info.cell[·] ≡ ℤ[2,·]
    ((⍰ matrix).element[2,2] ↑ cells) ≡ ⟨mixed: matrix⟩
    ([ℤ])[2] ≡ ℤ[1,2]
    (ℤ[·] ↑ (⊂ 3)‿(⊂ 5)) ≡ ⟨mixed: 3‿5⟩
    (text[·] ↑ (⊂ "λ")‿(⊂ "hi")) ≡ ⟨mixed: "λ"‿"hi"⟩
    (flag[·] ↑ (⊂ false)‿(⊂ true)) ≡ ⟨mixed: false‿true⟩
    (ℚ[2] ↑ (⊂ 1r3)‿(⊂ 5r7)) ≡ ⟨mixed: 1r3‿5r7⟩
    (i32[2] ↑ (⊂ 7i32)‿(⊂ 7)) ≡ ⟨mismatch: 1⟩
    (ℤ[·,2] ↑ (⊂ 1‿2)‿(⊂ [3])) ≡ ⟨mismatch: 1⟩
    (ℤ[1,·] ↑ cells) ≡ ⟨mismatch: 1⟩
    (ℤ[3,·] ↑ cells) ≡ ⟨mismatch: 2⟩
    (ℤ[·,·] ↑ (⊂ 1‿2)‿(⊂ 1‿2‿3)) ≡ ⟨mismatch: 1⟩
    (ℤ[·,·] ↑ (⊂ 1‿2)‿(⊂ 3)) ≡ ⟨mismatch: 1⟩
    (ℤ[·] ↑ [⊂ [4]]) ≡ ⟨mismatch: 0⟩
"Leading labels and length variables constrain the assembled frame" ⊨
    rows ← (⊂ (1‿2)@[b])‿(⊂ (3‿4)@[b])
    want ← ⟨mixed: matrix@[a,b]⟩
    (ℤ[a:n,b:n] ↑ rows) ≡ want
    (ℤ[a:n,b:n] Make rows@[a]) ≡ want
    (ℤ[a:n,b:n] ↑ rows@[c]) ≡ ⟨mismatch: 0⟩
    (ℤ[a:n,b:n] ↑ 1 ↑ rows) ≡ ⟨mismatch: 0⟩
    (ℤ[a:n,c:n] ↑ rows) ≡ ⟨mismatch: 0⟩
    (ℤ[a:n,b:n] ↑ cells) ≡ ⟨mismatch: 0⟩
    (∷ (u16[row:·, col:3] ↑ []).mixed) ≡ u16[row:0,col:3]
    (∷ (u16[row:n, col:n] ↑ []).mixed) ≡ u16[row:0,col:0]
    (u16[·,·] ↑ []) ≡ ⟨mismatch: 0⟩
    (∷ (f32[2,0] ↑ (⊂ [])‿(⊂ [])).mixed) ≡ f32[2,0]
    (∷ (f64[·] ↑ []).mixed) ≡ f64[0]
    (ℤ[·,2] Make [⊂ 4‿5]) ≡ ⟨mixed: 1‿2 ⍴ 4‿5⟩
`)
	for _, mode := range bothModes {
		env.test(t, path, 2, mode...)
	}
	plan := run(t, "explain", path, "--tests", "--ir")
	requireText(t, plan, "hp_mix_as", "hp_take_reversed")
}

func testMixForms(t *testing.T) {
	env := installed(t)
	path := env.write(t, `key ← ⍠ ℤ
other ← ⍠ ℤ
id ← key ⊂ ℤ
a ← ⟨value: 1, notes: [3]⟩
b ← ⟨value: 2, notes: 4‿5⟩
row ← ⟨value: ℤ, notes: ℤ[·]⟩
fixed ← ⟨value: ℤ, notes: ℤ[1]⟩
shared ← ⟨value: ℤ, notes: ℤ[item:k]⟩
first ← ⟨id: 4, item: ⟨value: 8⟩⟩
second ← ⟨id: 6, item: ⟨error: "missing"⟩⟩
choice ← ⟨value: ℤ⟩ ∪ ⟨error: text⟩
record ← ⟨id: ℤ, item: choice⟩
"Ragged fields preserve all constraints after assembly" ⊨
    (row[·] ↑ (⊂ a)‿(⊂ b)) ≡ ⟨mixed: a‿b⟩
    a‿b ⍰ row[2]
    ¬ a‿b ⍰ fixed[2]
    (fixed[2] ↑ (⊂ a)‿(⊂ b)) ≡ ⟨mismatch: 1⟩
    rows ← ⟨value: 1, notes: [3]@[item]⟩‿⟨value: 2, notes: (4‿5)@[item]⟩
    ¬ rows ⍰ shared[·]
    (shared[·] ↑ ↓ rows) ≡ ⟨mismatch: 1⟩
    ¬ ⟨rows: rows⟩ ⍰ ⟨rows: shared[2]⟩
    ¬ (⊂ [1])‿(⊂ 2‿3) ⍰ (⊂ ℤ[1])[2]
"Ordered alternatives and records with alternative fields" ⊨
    ⟨mixed: answers⟩ ↞ choice[·] ↑ (⊂ first.item)‿(⊂ second.item)
    answers ⍰ choice[2]
    answers[0] ≡ first.item
    answers[1] ≡ second.item
    ((⍰ answers).choices[1].pattern) ≡ ⟨error: text⟩
    (choice[·] ↑ (⊂ first.item)‿(⊂ ⟨error: 3⟩)) ≡ ⟨mismatch: 1⟩
    ⟨mixed: dataset⟩ ↞ record[·] ↑ (⊂ first)‿(⊂ second)
    dataset ⍰ record[2]
    dataset[0] ≡ first
    dataset[1] ≡ second
    dataset.id ≡ 4‿6
    [first.item] ⍰ choice[1]
    ¬ [⟨value: "wrong"⟩] ⍰ choice[1]
"Nominal values stay distinct" ⊨
    ⟨mixed: keys⟩ ↞ id[·] ↑ (⊂ key ⊂ 7)‿(⊂ key ⊂ 8)
    keys ⍰ id[2]
    (key ⊃ keys[1]) ≡ 8
    (id[·] ↑ (⊂ key ⊂ 7)‿(⊂ other ⊂ 8)) ≡ ⟨mismatch: 1⟩
`)
	for _, mode := range bothModes {
		env.test(t, path, 3, mode...)
	}
}

func testMixMatrices(t *testing.T) {
	rng := rand.New(rand.NewSource(13289))
	var body strings.Builder
	for _, f := range integerForms() {
		fmt.Fprintf(&body, "\"Packed %s\" ⊨\n", f.name)
		for _, n := range []int{1, 2, 3, 7, 15, 16, 17, 31, 32, 33, 65} {
			data := make([]uint64, 3*n)
			for i := range data {
				data[i] = rng.Uint64() & f.mask()
			}
			var rows []string
			for i := 0; i < 3; i++ {
				rows = append(rows, "(⊂ "+f.strand(data[i*n:(i+1)*n])+")")
			}
			fmt.Fprintf(&body, "    (%s[·,%d] ↑ %s) ≡ ⟨mixed: 3‿%d ⍴ %s⟩\n",
				f.name, n, strings.Join(rows, "‿"), n, f.strand(data))
		}
	}
	env := installed(t)
	path := env.write(t, body.String())
	for _, opts := range bothModes {
		env.test(t, path, len(integerForms()), opts...)
	}
}

func testMixFaults(t *testing.T) {
	for _, line := range []string{"ℤ[2] ↑ 1‿2", "ℤ[·] ↑ ⊂ 3", "ℤ[2] ↑ 2‿1 ⍴ (⊂ 1)‿(⊂ 2)", "f32[·] ↑ \"items\""} {
		path := source(t, "⎕ std.io.console.Print "+line+"\n")
		var saved string
		for _, mode := range bothModes {
			reply := command{exit: 1}.execute(t, tool(t), append([]string{"run", path}, mode...)...)
			err := string(reply.stderr)
			requireText(t, err, "typed ↑ expects an array form and a vector of boxes")
			if saved != "" && saved != err {
				t.Fatalf("fault changed\n%s\n%s", saved, err)
			}
			saved = err
		}
	}
}
