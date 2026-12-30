package app

import (
	"fmt"
	"math/rand"
	"sort"
	"strings"
	"testing"
)

// Use a linear count for the independent oracle, including duplicate
// keys, bounds, and probes in the gaps of the sorted data.
func TestInsertion(t *testing.T) {
	t.Run("ordered", testOrderedInsertion)
	t.Run("lookup", testOrderedLookup)
	t.Run("faults", func(t *testing.T) {
		compareFaults(t, `Identity x ← x
Query id ←
    id ≡ "0" : (Identity 5) ⍋ 3
    id ≡ "1" : (Identity [1‿2 ⋄ 3‿4]) ⍒ 3
    id ≡ "2" : (Identity 1‿2) ⍋ 2u8
    id ≡ "3" : (Identity [⟨a: 1⟩]) ⍒ ⟨a: 1⟩
    id ≡ "4" : (Identity "x"‿"z") ⍋ ⊂ "q"
    id ≡ "5" : (Identity [] ∷ i32[0]) ⍋ 2
    0
⎕ Main env ⇐
    printed ← ⎕ std.io.console.Print Query env.argv[0]
    0
`, 6, "")
	})
}

const sortedPickers = `index Lookup id ←
    i ← index.ticks ⍋ id
    i = ≢ index.ticks : ⟨before: i⟩
    index.ticks[i] ≢ id : ⟨before: i⟩
    ⟨price: index.prices[i]⟩
record Reverse id ←
    position ← record.times ⍒ id
    (≢ record.times) = position : ⟨missing: position⟩
    id ≢ record.times[position] : ⟨missing: position⟩
    ⟨present: record.data[position]⟩
`

func testOrderedLookup(t *testing.T) {
	var code strings.Builder
	code.WriteString(sortedPickers)
	code.WriteString(`"Probe order and projection" ⊨
    data ← ⟨ticks: 2‿2‿7‿11, prices: "a"‿"b"‿"c"‿"d"⟩
    (data Lookup 2) ≡ ⟨price: "a"⟩
    (data Lookup 8) ≡ ⟨before: 3⟩
    (data Lookup 11) ≡ ⟨price: "d"⟩
    (data Lookup 22) ≡ ⟨before: 4⟩
    (⟨ticks: b""⟩ Lookup 3u8) ≡ ⟨before: 0⟩
    (⟨ticks: 1‿3⟩ Lookup 2) ≡ ⟨before: 1⟩
    (⟨ticks: "a"‿"b", prices: [1‿2 ⋄ 3‿4]⟩ Lookup "b") ≡ ⟨price: 3‿4⟩
    r ← ⟨times: "λ"‿"a"‿"", data: ⟨id: 4⟩‿⟨id: 5⟩‿⟨id: 6⟩⟩
    (r Reverse "λ") ≡ ⟨present: ⟨id: 4⟩⟩
    (r Reverse "z") ≡ ⟨missing: 1⟩
    nan ← 0f64 ÷ 0f64
    floats ← ⟨times: 9f64‿¯0f64‿0f64‿nan, data: 4‿5‿6‿7⟩
    (floats Reverse 0f64) ≡ ⟨missing: 1⟩
    (floats Reverse ¯0f64) ≡ ⟨present: 5⟩
    (floats Reverse nan) ≡ ⟨present: 7⟩
`)
	for _, f := range integerForms() {
		fmt.Fprintf(&code, "\"%s typed hits\" ⊨\n    row ← ⟨ticks: %s, prices: 1‿2‿3‿4⟩\n",
			f.name, f.strand([]uint64{1, 2, 2, 6}))
		for k, pos := range []int{0, 0, 1, 3, 3, 3, 3, 4} {
			key, value := "before", pos
			if k == 1 || k == 2 || k == 6 {
				key, value = "price", pos+1
			}
			fmt.Fprintf(&code, "    (row Lookup %s) ≡ ⟨%s: %d⟩\n", f.literal(uint64(k)), key, value)
		}
	}
	app := source(t, code.String())
	plan := run(t, "explain", app, "--tests", "--ir")
	if n := strings.Count(plan, "hp_ordered_lookup"); n != 2 {
		t.Fatalf("got %d ordered probes", n)
	}
	for _, mode := range bothModes {
		run(t, append([]string{"test", app}, mode...)...)
	}
	compareFaults(t, sortedPickers+`Try mode ←
    mode ≡ "0" : ⟨ticks: 1‿2⟩ Lookup 1
    mode ≡ "1" : ⟨ticks: 1‿2, prices: [4]⟩ Lookup 2
    mode ≡ "2" : ⟨ticks: 1‿2⟩ Lookup "mismatch"
    mode ≡ "3" : ⟨ticks: 1‿2⟩ Lookup 1‿2
    mode ≡ "4" : ⟨data: b"xyz"⟩ Reverse 2u8
    ⟨times: b"cba"⟩ Reverse 98u8
⎕ Main env ⇐
    printed ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 6, "")
}

func testOrderedInsertion(t *testing.T) {
	var tests strings.Builder
	rng := rand.New(rand.NewSource(35097))
	for _, f := range integerForms() {
		for _, n := range []int{0, 1, 2, 7, 32, 63, 128, 255, 513} {
			keys := make([]uint64, n)
			for i := range keys {
				keys[i] = rng.Uint64() & f.mask()
				if i%3 == 2 {
					keys[i] = keys[i-1]
				}
			}
			lo, hi := f.bounds()
			probes := []uint64{lo, hi, 0, 1}
			for i := 0; i < 32; i++ {
				v := rng.Uint64() & f.mask()
				if n > 0 && i%2 == 0 {
					v = keys[rng.Intn(n)]
				}
				probes = append(probes, v)
			}
			fmt.Fprintf(&tests, "\"%s boundaries for %d keys\" ⊨\n    p ← %s\n", f.name, n, f.strand(probes))
			for j, glyph := range []string{"⍋", "⍒"} {
				before := func(a, b uint64) bool {
					if j == 1 {
						return f.less(b, a)
					}
					return f.less(a, b)
				}
				sort.Slice(keys, func(i, j int) bool { return before(keys[i], keys[j]) })
				want := make([]int, len(probes))
				for i, v := range probes {
					for _, key := range keys {
						if before(key, v) {
							want[i]++
						}
					}
				}
				name := []string{"asc", "desc"}[j]
				fmt.Fprintf(&tests, "    %s ← %s\n    (%s %s p) ≡ %s\n    (%s %s p[0]) = %d\n",
					name, f.strand(keys), name, glyph, ordinalStrand(want), name, glyph, want[0])
			}
		}
	}
	tests.WriteString(`"Other ordered cells" ⊨
    ([] ⍋ 1‿5) ≡ 0‿0
    (3‿5 ⍋ []) ≡ ([] ∷ ℤ[0])
    (1‿2‿2‿4 ⍋ 2‿3‿5) ≡ 1‿3‿4
    (4‿2‿2‿1 ⍒ 0‿2‿3) ≡ 4‿1‿1
    (¯1000000000000000000000000‿0‿1000000000000000000000000 ⍋ ¯1‿0‿1) ≡ 1‿1‿2
    (1r7‿1r3‿1r2 ⍋ 1r8‿2r6‿2r3) ≡ 0‿1‿3
    (""‿"ab"‿"ab"‿"λ"‿"🦊" ⍋ ""‿"ab"‿"β"‿"🌻"‿"🦊") ≡ 0‿1‿3‿4‿4
    ('λ'‿'β'‿'a' ⍒ '🛠'‿'λ'‿'b') ≡ 0‿0‿2
    (false‿false‿true ⍋ true‿false) ≡ 2‿0
    x ← [1‿2 ⋄ 3‿4]@[row,col]
    ((2‿4)@[key] ⍋ x) ≡ [0‿0 ⋄ 1‿1]@[row,col]
    (i32[·] ⍋ i32[x:2,y:·]) ≡ ℤ[x:2,y:·]
    (text[0] ⍒ "") ≡ ℤ
    (1‿9‿2‿7 ⍋ 5) = 3
`)
	for _, kind := range []string{"f32", "f64"} {
		fmt.Fprintf(&tests, `"Ties and NaNs %s" ⊨
    nan ← 0%s ÷ 0%s
    values ← nan‿0%s‿¯0%s‿1%s‿¯4%s‿nan
    (values[⍋ values] ⍋ values) ≡ 4‿1‿1‿3‿0‿4
    (values[⍒ values] ⍒ values) ≡ 4‿1‿1‿0‿3‿4
`, kind, kind, kind, kind, kind, kind, kind)
	}
	app := source(t, tests.String())
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_insert_up", "hp_insert_down")
	for _, opts := range bothModes {
		run(t, append([]string{"test", app}, opts...)...)
	}
}
