package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const inventory = `
Encode x ←
    lo ← 256 ∣ x
    hi ← ⌊ x ÷ 256
    image ← , ⍉ 2‿7 ⍴ lo , hi
    (u8 ⍕ image).packed

Inspect x ←
    bytes ← Encode x
    k ← 2 × ⍳ 7
    (⊥ bytes[k]) + 256 × ⊥ bytes[k + 1]

count Process bytes ←
    xs ← ⊥ bytes
    initial ← 7 ↑ xs
    state Move p ←
        i ← xs[p]
        j ← xs[p + 1]
        amount ← xs[p + 2]
        stock ← state.items
        stock[i] < amount : ⟨items: stock, log: (state.log , [3u8])⟩
        reduced ← {⍵ - amount}⌾_[i] stock
        next ← {⍵ + amount}⌾_[j] reduced
        next[j] < amount : ⟨items: next, log: (state.log , [4u8])⟩
        xs[p + 3] = 0 : ⟨items: stock, log: (state.log , [2u8])⟩
        0 = 5 ∣ ≢ state.log : ⟨items: (Inspect next), log: (state.log , [1u8])⟩
        ⟨items: next, log: (state.log , [1u8])⟩
    start ← ⟨items: initial, log: b""⟩
    last ← start Move/ 7 + 4 × ⍳ count
    (Encode last.items) , last.log

v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print (⊥ v[0]) Process (u8 ⍕ 1 ↓ v).packed
`

func TestOrderedEdits(t *testing.T) {
	env := installed(t)
	src := env.write(t, inventory)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "hp_try_ordered_edits", "conserved total", "7 cells")
	base := env.build(t, src, "reference", "--no-opt")
	exe := env.build(t, src, "orders")
	rng := rand.New(rand.NewSource(320))
	for _, n := range []int{0, 1, 2, 4, 5, 6, 9, 20, 127, 263} {
		var row strings.Builder
		items := []int{240, 250, 0, 20, 4, 5, 13}
		fmt.Fprintf(&row, "%d 240 250 0 20 4 5 13", n)
		log := []int{}
		for k := 0; k < n; k++ {
			i, j, amount, commit := rng.Intn(7), rng.Intn(7), rng.Intn(57), rng.Intn(3)
			switch k {
			case 0:
				i, j, amount, commit = 0, 1, 25, 1
			case 1:
				i, j, amount, commit = 1, 1, 230, 1
			case 2:
				i, j, amount, commit = 1, 2, 199, 0
			case 3:
				i, j, amount, commit = 2, 1, 1, 1
			}
			fmt.Fprintf(&row, " %d %d %d %d", i, j, amount, commit)
			switch {
			case items[i] < amount:
				log = append(log, 3)
			case commit == 0:
				log = append(log, 2)
			default:
				items[i] -= amount
				items[j] += amount
				log = append(log, 1)
			}
		}
		var image []int
		for _, v := range items {
			image = append(image, v%256, v/256)
		}
		want := fmt.Sprint(append(image, log...))
		for _, test := range []string{exe, base} {
			env.success(t, test, row.String()+"\n", want)
		}
	}
	// Bounds checks may be stricter than a particular execution path.
	// Fallback must repeat a skipped lookup or a real fault exactly.
	const seed = " 240 250 0 20 4 5 13 "
	for _, tc := range []struct {
		input string
		exit  int
	}{
		{"1" + seed + "7 2 4 1", 1}, {"1" + seed + "0 255 3 0", 1},
		{"2" + seed + "0 1 4 1 1 2 8", 1}, {"1" + seed + "2 255 1 1", 0},
		{"2" + seed + "0 3 25 1 9 2 8 1", 1}, {"0 4 9 3", 1},
	} {
		a, b := env.invoke(t, base, tc.input+"\n", tc.exit)
		x, y := env.invoke(t, exe, tc.input+"\n", tc.exit)
		if a != x || b != y {
			t.Fatalf("fallback on %q got %q %q, want %q %q", tc.input, x, y, a, b)
		}
	}
	for _, change := range [][2]string{
		{"256 × ⊥", "255 × ⊥"},
		{"stock ← state.items", "stock ← initial"},
		{"items: (Inspect next)", "items: (Inspect stock)"},
		{"next ← {⍵ + amount}", "next ← {⍵ + 1}"},
		{"hi ← ⌊ x ÷ 256", "hi ← ⌊ x ÷ 255"},
	} {
		src = env.write(t, strings.Replace(inventory, change[0], change[1], 1))
		excludeText(t, env.compiler(t, "explain", src, "--ir"), "hp_try_ordered_edits")
	}
	// Removing one side of the transfer means the total can grow.
	// A word overflow must replay, even when only the log is visible.
	src = env.write(t, `
Accumulate d ←
    xs ← ⊥ d.data
    s Add p ←
        i ← xs[p]
        v ← xs[p + 1]
        updated ← {⍵ + v}⌾_[i] s.bins
        updated[i] < v : ⟨bins: updated, bytes: (s.bytes , [8u8])⟩
        ⟨bins: updated, bytes: (s.bytes , [7u8])⟩
    start ← ⟨bins: 4 ↑ xs, bytes: b""⟩
    result ← start Add/ 4 + 2 × ⍳ d.n
    result.bytes
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Accumulate ⟨data: (u8 ⍕ 1 ↓ v).packed, n: ⊥ v[0]⟩
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "hp_try_ordered_edits", "checked range")
	exe = env.build(t, src, "growth")
	for _, n := range []int{2, 256, 257, 258, 512} {
		env.success(t, exe, fmt.Sprintf("%d 255 0 0 0%s\n", n, strings.Repeat(" 0 255", n)), "[7"+strings.Repeat(" 7", n-1)+"]")
	}
}
